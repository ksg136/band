// 4단계: 본체 (Jarduino Mega)
// - Uno(돌림곡)로 지금 음 보내기: Serial2 (16번 TX2) → Uno D10, 9600, 50ms마다
// - Timer1 인터럽트 박자 클럭, LCD 박자 표시, 13번 LED 메트로놈 (1단계)
// - Nano(왼손)에서 음 번호 받기: Serial1 (19번 RX1), 9600
// - 초음파(Trig 39, Echo 40) 손 높이 → 옥타브, 손을 치우면 쉼표
// - 9번 → LM386 → 스피커로 계속 소리
// - 시리얼 모니터(115200, 줄 끝 없음)
//     + / - : BPM 10씩 올리기 / 내리기 (60~200)
//     1~5, 0 : Nano 연결이 끊겼을 때만 직접 음 내기 (테스트용)

#include <LiquidCrystal.h>

LiquidCrystal clcd(46, 48, 47, 42, 43, 44, 45);

const int SPEAKER_PIN = 9;
const int BEAT_LED = 13;
const int BEATS_PER_BAR = 4;
const int TRIG = 39;
const int ECHO = 40;

// 5음 (가운데 옥타브): 도 레 미 파 솔 (C5 D5 E5 F5 G5)
// 이전: 도 레 미 솔 라 (5음 음계) — 12-11에 도레미파솔로 변경
const int NOTES[] = {523, 587, 659, 698, 784};
const char* LETTERS[]   = {"C", "D", "E", "F", "G"};
const char* SYLLABLES[] = {"do", "re", "mi", "fa", "sol"};

// ---- 초음파 높이 (2-2에서 맞춘 값, cm) ----
const int LOW_TOP   = 8;
const int MID_TOP   = 13;
const int REST_OVER = 22;
const int HYST_CM   = 1;
const unsigned long REST_MS = 150;
// ------------------------------------------

const unsigned long LINK_TIMEOUT = 300;  // 이 시간 동안 Nano 소식이 없으면 끊김으로 봄

volatile unsigned long beatTick = 0;
unsigned long lastTick = 0;
unsigned long ledOnAt = 0;
int bpm = 100;

// 왼손에서 받은 값
int handNote = 0;
int handRoll = 0;
int handEmg = 0;
unsigned long lastPacketAt = 0;
bool linkWasOk = false;

// 초음파
int octave = 2;            // 0 = 쉼표, 1 = 낮은, 2 = 가운데, 3 = 높은
int sonarCm = 999;
unsigned long farSince = 0;

// 지금 나는 소리
int curNote = -1;
int curOct = -1;
int manualNote = 0;
bool debugOn = false;

// ---- Timer1: 박자 간격마다 인터럽트 ----
void setBpm(int newBpm) {
  bpm = constrain(newBpm, 60, 200);
  unsigned long top = 62500UL * 60UL / bpm - 1;
  noInterrupts();
  TCCR1A = 0;
  TCCR1B = 0;
  TCNT1 = 0;
  OCR1A = (unsigned int)top;
  TCCR1B |= (1 << WGM12);
  TCCR1B |= (1 << CS12);
  TIMSK1 |= (1 << OCIE1A);
  interrupts();
}

ISR(TIMER1_COMPA_vect) {
  beatTick++;
}

// ---- Nano 패킷 받기 ----
// [0xAA][음 번호][기울기][근육][확인용 합]
void readLink() {
  static uint8_t pkt[5];
  static int idx = 0;
  while (Serial1.available()) {
    uint8_t c = Serial1.read();
    if (idx == 0) {
      if (c == 0xAA) pkt[idx++] = c;   // 시작표시를 찾을 때까지 버림
      continue;
    }
    pkt[idx++] = c;
    if (idx == 5) {
      idx = 0;
      uint8_t sum = (uint8_t)(pkt[1] + pkt[2] + pkt[3]);
      if (sum == pkt[4] && pkt[1] >= 1 && pkt[1] <= 5) {
        handNote = pkt[1];
        handRoll = (int8_t)pkt[2];
        handEmg = pkt[3];
        lastPacketAt = millis();
      }
    }
  }
}

bool linkOk() {
  return lastPacketAt != 0 && millis() - lastPacketAt < LINK_TIMEOUT;
}

// ---- 초음파 ----
int readCm() {
  digitalWrite(TRIG, LOW);
  delayMicroseconds(2);
  digitalWrite(TRIG, HIGH);
  delayMicroseconds(10);
  digitalWrite(TRIG, LOW);
  unsigned long us = pulseIn(ECHO, HIGH, 12000UL);  // 최대 12ms (센서가 늦게 대답해도 기다림)
  if (us == 0) return 999;
  return us / 58;
}

int median3(int a, int b, int c) {
  if (a > b) { int t = a; a = b; b = t; }
  if (b > c) { int t = b; b = c; c = t; }
  if (a > b) { int t = a; a = b; b = t; }
  return b;
}

int zoneOf(int cm) {
  if (cm < LOW_TOP) return 1;
  if (cm < MID_TOP) return 2;
  return 3;
}

void updateSonar() {
  static unsigned long lastPing = 0;
  if (millis() - lastPing < 60) return;   // 60ms 간격
  lastPing = millis();

  static int h[3] = {999, 999, 999};
  static int i = 0;
  h[i] = readCm();
  i = (i + 1) % 3;
  sonarCm = median3(h[0], h[1], h[2]);

  if (sonarCm > REST_OVER) {
    if (farSince == 0) farSince = millis();
    if (millis() - farSince >= REST_MS) octave = 0;
  } else {
    farSince = 0;
    if (octave == 0) {
      octave = zoneOf(sonarCm);
    } else {
      int lowEdge  = (octave == 1) ? -100 : (octave == 2 ? LOW_TOP : MID_TOP);
      int highEdge = (octave == 1) ? LOW_TOP : (octave == 2 ? MID_TOP : 1000);
      if (sonarCm < lowEdge - HYST_CM || sonarCm > highEdge + HYST_CM) octave = zoneOf(sonarCm);
    }
  }
}

// ---- 소리 ----
int freqOf(int n, int oct) {
  int f = NOTES[n - 1];
  if (oct == 1) f /= 2;
  if (oct == 3) f *= 2;
  return f;
}

void updateSound() {
  int n, oct;
  if (linkOk()) {
    n = handNote;
    oct = octave;
  } else {
    n = manualNote;   // Nano가 없을 때는 키보드 테스트
    oct = 2;
  }
  if (n == 0 || oct == 0) { n = 0; oct = 0; }

  if (n == curNote && oct == curOct) return;   // 바뀐 게 없으면 tone()을 다시 부르지 않음
  curNote = n;
  curOct = oct;
  if (n == 0) noTone(SPEAKER_PIN);
  else        tone(SPEAKER_PIN, freqOf(n, oct));
  showNote();

  Serial.print("note ");
  if (n == 0) Serial.println("rest");
  else {
    Serial.print(LETTERS[n - 1]);
    Serial.print(3 + oct);
    Serial.print(" ");
    Serial.println(SYLLABLES[n - 1]);
  }
}

// ---- Uno(돌림곡)로 지금 음 보내기: Serial2 (16번 TX2), 9600 ----
// 패킷 5바이트: [0xBB][주파수 위][주파수 아래][BPM][확인용 합]
void sendToUno() {
  static unsigned long last = 0;
  if (millis() - last < 50) return;   // 1초에 20번
  last = millis();
  uint16_t f = (curNote > 0 && curOct > 0) ? freqOf(curNote, curOct) : 0;
  uint8_t hi = f >> 8;
  uint8_t lo = f & 0xFF;
  uint8_t b = (uint8_t)bpm;
  Serial2.write(0xBB);
  Serial2.write(hi);
  Serial2.write(lo);
  Serial2.write(b);
  Serial2.write((uint8_t)(hi + lo + b));
}

// ---- LCD ----
void showBeat(unsigned long tick) {
  int beat = tick % BEATS_PER_BAR + 1;
  clcd.setCursor(0, 0);
  clcd.print("BPM ");
  clcd.print(bpm);
  clcd.print("  Beat ");
  clcd.print(beat);
  clcd.print("/");
  clcd.print(BEATS_PER_BAR);
  clcd.print("  ");
}

void showNote() {
  clcd.setCursor(0, 1);
  clcd.print("Note: ");
  if (curNote <= 0) {
    clcd.print("rest");
  } else {
    clcd.print(LETTERS[curNote - 1]);
    clcd.print(3 + curOct);       // 낮은 = 4, 가운데 = 5, 높은 = 6
    clcd.print(" ");
    clcd.print(SYLLABLES[curNote - 1]);
  }
  clcd.print("          ");
  clcd.setCursor(15, 1);
  clcd.print(linkOk() ? "*" : " ");   // 오른쪽 아래 * = 왼손 연결됨
}

void setup() {
  Serial.begin(115200);
  Serial1.begin(9600);   // Nano(왼손)에서 받기
  Serial2.begin(9600);   // Uno(돌림곡)로 보내기
  pinMode(BEAT_LED, OUTPUT);
  pinMode(TRIG, OUTPUT);
  pinMode(ECHO, INPUT);
  clcd.begin(16, 2);
  clcd.clear();
  setBpm(bpm);
  showBeat(0);
  curNote = 0;
  curOct = 0;
  showNote();
  Serial.println("Hub_Mega step2 ready");
  Serial.println("+/-: BPM, 1-5/0: test note (when hand not connected), d: debug");
}

void loop() {
  // 1) 박자
  noInterrupts();
  unsigned long tick = beatTick;
  interrupts();
  if (tick != lastTick) {
    lastTick = tick;
    showBeat(tick);
    digitalWrite(BEAT_LED, HIGH);
    ledOnAt = millis();
  }
  if (digitalRead(BEAT_LED) == HIGH && millis() - ledOnAt > 100) {
    digitalWrite(BEAT_LED, LOW);
  }

  // 2) 왼손, 초음파 읽고 소리 바꾸기
  readLink();
  updateSonar();
  updateSound();
  sendToUno();

  // 3) 연결 상태가 바뀌면 알려 주기
  bool ok = linkOk();
  if (ok != linkWasOk) {
    linkWasOk = ok;
    Serial.println(ok ? "hand connected" : "hand lost");
    showNote();
  }

  // 4) 확인용 값 출력 (d 키로 켜고 끄기)
  static unsigned long lastDebug = 0;
  if (debugOn && millis() - lastDebug >= 300) {
    lastDebug = millis();
    Serial.print("cm:");
    Serial.print(sonarCm > 100 ? 100 : sonarCm);
    Serial.print(" octave:");
    Serial.print(octave);
    Serial.print(" handNote:");
    Serial.print(handNote);
    Serial.print(" roll:");
    Serial.println(handRoll);
  }

  // 5) 키보드 입력
  if (Serial.available()) {
    char c = Serial.read();
    if (c >= '0' && c <= '5') {
      manualNote = c - '0';
    } else if (c == 'd') {
      debugOn = !debugOn;   // d: 초음파·왼손 값 보기 켜기/끄기
    } else if (c == '+') {
      setBpm(bpm + 10);
      Serial.print("BPM ");
      Serial.println(bpm);
    } else if (c == '-') {
      setBpm(bpm - 10);
      Serial.print("BPM ");
      Serial.println(bpm);
    }
  }
}
