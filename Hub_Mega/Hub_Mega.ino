// 1단계: 본체 박자 클럭 (Jarduino Mega 단독)
// - Timer1 인터럽트로 박자를 만든다 (tone()은 Timer2를 쓰므로 겹치지 않음)
// - LCD 1줄: BPM과 박자(1~4), 2줄: 현재 음
// - 박자마다 보드 LED(13번)가 짧게 깜빡임 (메트로놈)
// - 시리얼 모니터(115200, 줄 끝 없음)
//     1~5 : 음계 음을 계속 소리냄 (스피커 연결 전엔 LCD에만 표시)
//     0   : 무음
//     + / - : BPM 10씩 올리기 / 내리기 (60~200)

#include <LiquidCrystal.h>

LiquidCrystal clcd(46, 48, 47, 42, 43, 44, 45);  // 자두이노 LCD (RS, R/W, E, DB4~DB7)

const int SPEAKER_PIN = 9;       // LM386 IN (내일 연결)
const int BEAT_LED = 13;         // 보드 내장 LED
const int BEATS_PER_BAR = 4;     // 4박자

// 5음 음계: 도 레 미 솔 라 (C5 D5 E5 G5 A5)
const int NOTES[] = {523, 587, 659, 784, 880};
const char* NOTE_NAMES[] = {"-", "C5 do", "D5 re", "E5 mi", "G5 sol", "A5 la"};

volatile unsigned long beatTick = 0;   // 인터럽트가 올리는 박자 수
unsigned long lastTick = 0;
unsigned long ledOnAt = 0;
int bpm = 100;
int currentNote = 0;                   // 0 = 무음, 1~5 = 음계 음

// ---- Timer1: 박자 간격마다 인터럽트 ----
void setBpm(int newBpm) {
  bpm = constrain(newBpm, 60, 200);
  // 16MHz / 256 = 62500 tick/초 → 한 박 = 62500 * 60 / BPM tick
  unsigned long top = 62500UL * 60UL / bpm - 1;
  noInterrupts();
  TCCR1A = 0;
  TCCR1B = 0;
  TCNT1 = 0;
  OCR1A = (unsigned int)top;
  TCCR1B |= (1 << WGM12);              // CTC 모드
  TCCR1B |= (1 << CS12);               // 분주비 256
  TIMSK1 |= (1 << OCIE1A);             // 비교 일치 인터럽트 켜기
  interrupts();
}

ISR(TIMER1_COMPA_vect) {
  beatTick++;
}

// ---- 소리 ----
void playNote(int n) {
  currentNote = n;
  if (n == 0) noTone(SPEAKER_PIN);
  else        tone(SPEAKER_PIN, NOTES[n - 1]);   // 다음 명령까지 계속 소리
  showNote();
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
  clcd.print(NOTE_NAMES[currentNote]);
  clcd.print("          ");
}

void setup() {
  Serial.begin(115200);
  pinMode(BEAT_LED, OUTPUT);
  clcd.begin(16, 2);
  clcd.clear();
  setBpm(bpm);
  showBeat(0);
  showNote();
  Serial.println("Hub_Mega step1 ready");
  Serial.println("1-5: note, 0: mute, +/-: BPM");
}

void loop() {
  // 1) 새 박자가 왔는지 확인
  noInterrupts();
  unsigned long tick = beatTick;
  interrupts();

  if (tick != lastTick) {
    lastTick = tick;
    showBeat(tick);
    digitalWrite(BEAT_LED, HIGH);
    ledOnAt = millis();
    Serial.print("beat ");
    Serial.println(tick % BEATS_PER_BAR + 1);
  }

  // 2) LED는 0.1초만 켜기
  if (digitalRead(BEAT_LED) == HIGH && millis() - ledOnAt > 100) {
    digitalWrite(BEAT_LED, LOW);
  }

  // 3) 시리얼 입력 처리
  if (Serial.available()) {
    char c = Serial.read();
    if (c >= '0' && c <= '5') {
      playNote(c - '0');
      Serial.print("note ");
      Serial.println(NOTE_NAMES[currentNote]);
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
