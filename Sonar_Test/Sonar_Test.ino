// 2-2단계: Mega + HC-SR04 손 높이 → 옥타브 / 쉼표 테스트
// 배선: 자두이노 초음파 자리 그대로 (Trig 39, Echo 40) — 수업 Sonar 예제와 같은 핀
// 센서는 바닥에 놓고 위를 보게, 그 위에서 왼손을 올렸다 내렸다 한다.

const int TRIG = 39;
const int ECHO = 40;

// ---- 여기 숫자만 바꿔서 조절 (단위 cm) ----
// 실측: 낮게 5cm, 중간 10cm, 높게 15cm → 경계는 그 사이
const int LOW_TOP   = 8;    // 이보다 낮으면 낮은 옥타브 (5cm 근처)
const int MID_TOP   = 13;   // 이보다 낮으면 가운데 옥타브 (10cm 근처), 높으면 높은 옥타브 (15cm 근처)
const int REST_OVER = 22;   // 이보다 멀거나 손이 없으면 쉼표(소리 멈춤)
const int HYST_CM   = 1;    // 경계에서 덜덜 떨리지 않게 하는 여유 거리
const unsigned long REST_MS = 150;  // 이 시간 동안 계속 손이 없어야 쉼표
// ----------------------------------------------

int octave = 2;   // 0 = 쉼표, 1 = 낮은, 2 = 가운데, 3 = 높은
unsigned long farSince = 0;

// 거리 한 번 재기 (cm). 손이 없어서 소리가 안 돌아오면 999
int readCm() {
  digitalWrite(TRIG, LOW);
  delayMicroseconds(2);
  digitalWrite(TRIG, HIGH);
  delayMicroseconds(10);
  digitalWrite(TRIG, LOW);
  unsigned long us = pulseIn(ECHO, HIGH, 30000UL);  // 최대 30ms 기다림 (약 5m)
  if (us == 0) return 999;
  return us / 58;
}

// 세 번 재서 가운데 값 쓰기 (가끔 튀는 값 버리기)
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

void setup() {
  Serial.begin(115200);
  pinMode(TRIG, OUTPUT);
  pinMode(ECHO, INPUT);
  Serial.println("Sonar test ready");
}

void loop() {
  static int h[3] = {999, 999, 999};
  static int i = 0;
  h[i] = readCm();
  i = (i + 1) % 3;
  int cm = median3(h[0], h[1], h[2]);

  if (cm > REST_OVER) {
    // 손이 멀어짐 → 잠깐(REST_MS) 계속되면 쉼표
    if (farSince == 0) farSince = millis();
    if (millis() - farSince >= REST_MS) octave = 0;
  } else {
    farSince = 0;
    if (octave == 0) {
      octave = zoneOf(cm);   // 쉼표에서 돌아오면 바로 해당 옥타브
    } else {
      // 경계 근처에서는 여유 거리만큼 넘어가야 바뀜
      int lowEdge  = (octave == 1) ? -100 : (octave == 2 ? LOW_TOP : MID_TOP);
      int highEdge = (octave == 1) ? LOW_TOP : (octave == 2 ? MID_TOP : 1000);
      if (cm < lowEdge - HYST_CM || cm > highEdge + HYST_CM) octave = zoneOf(cm);
    }
  }

  static unsigned long last = 0;
  if (millis() - last >= 100) {
    last = millis();
    Serial.print("cm:");
    Serial.print(cm > 100 ? 100 : cm);   // 그래프가 999로 튀지 않게 100에서 자름
    Serial.print(" octave:");
    Serial.println(octave * 10);          // 그래프에서 잘 보이게 10배 (0 = 쉼표)
  }
  delay(60);   // 초음파는 최소 60ms 간격으로 재야 메아리가 안 섞임
}
