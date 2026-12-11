// 4단계: 돌림곡 (Arduino Uno R3)
// - Mega가 50ms마다 보내는 "지금 나는 음(주파수)"을 기억해 두었다가
//   정해진 박 수(기본 8박) 뒤에 한 옥타브 위로 똑같이 연주한다.
// 배선(유선):
//   Mega 16번(TX2) → Uno D10,  Mega GND → Uno GND,  Mega 5V → Uno 5V (USB 대신 전원)
//   Uno 9번 → (저항) → 스피커 → GND
//   (6단계 무선 전환 때는 D10/D11에 HC-06을 꽂으면 같은 코드로 동작)
#include <SoftwareSerial.h>

SoftwareSerial link(10, 11);   // (받는 핀 RX = D10, 보내는 핀 TX = D11)

const int SPEAKER_PIN = 9;

// ---- 여기 숫자만 바꿔서 조절 ----
const int DELAY_BEATS = 8;     // 몇 박 뒤에 따라 부를지 (4/4박자에서 8박 = 2마디)
const int OCTAVE_UP   = 2;     // 2 = 한 옥타브 위, 1 = 같은 높이
// --------------------------------

const unsigned long SLOT_MS = 50;   // 50ms마다 한 칸씩 기록
const int SLOTS = 200;              // 최대 200칸 = 10초 (60 BPM에서 8박 = 8초)
uint16_t buf[SLOTS];                // 지나간 음을 적어 두는 원형 공책
int writeIdx = 0;

uint16_t liveFreq = 0;     // Mega에서 방금 받은 음
int bpm = 100;
unsigned long lastPacketAt = 0;
uint16_t playing = 0xFFFF;

// 패킷 5바이트: [0xBB][주파수 위][주파수 아래][BPM][확인용 합]
void readLink() {
  static uint8_t pkt[5];
  static int idx = 0;
  while (link.available()) {
    uint8_t c = link.read();
    if (idx == 0) {
      if (c == 0xBB) pkt[idx++] = c;
      continue;
    }
    pkt[idx++] = c;
    if (idx == 5) {
      idx = 0;
      uint8_t sum = (uint8_t)(pkt[1] + pkt[2] + pkt[3]);
      if (sum == pkt[4]) {
        liveFreq = ((uint16_t)pkt[1] << 8) | pkt[2];
        if (pkt[3] >= 40) bpm = pkt[3];
        lastPacketAt = millis();
      }
    }
  }
}

void setup() {
  Serial.begin(115200);
  link.begin(9600);
  for (int i = 0; i < SLOTS; i++) buf[i] = 0;
  Serial.println("Round_Uno ready");
}

void loop() {
  readLink();

  // Mega 소식이 0.3초 넘게 없으면 "조용함"으로 기록
  if (millis() - lastPacketAt > 300) liveFreq = 0;

  static unsigned long lastSlot = 0;
  if (millis() - lastSlot >= SLOT_MS) {
    lastSlot += SLOT_MS;
    if (millis() - lastSlot > 1000) lastSlot = millis();  // 너무 밀리면 다시 맞추기

    // 1) 지금 음을 공책에 적기
    buf[writeIdx] = liveFreq;

    // 2) DELAY_BEATS 박 전에 적어 둔 칸 찾기
    unsigned long delayMs = (unsigned long)DELAY_BEATS * 60000UL / bpm;
    int back = delayMs / SLOT_MS;
    if (back >= SLOTS) back = SLOTS - 1;
    int readIdx = (writeIdx - back + SLOTS) % SLOTS;
    uint16_t f = buf[readIdx];

    writeIdx = (writeIdx + 1) % SLOTS;

    // 3) 그 음을 한 옥타브 위로 연주 (바뀔 때만 tone 호출)
    if (f != playing) {
      playing = f;
      if (f == 0) noTone(SPEAKER_PIN);
      else        tone(SPEAKER_PIN, f * OCTAVE_UP);
      Serial.print("play ");
      Serial.println(f == 0 ? 0 : f * OCTAVE_UP);
    }
  }
}
