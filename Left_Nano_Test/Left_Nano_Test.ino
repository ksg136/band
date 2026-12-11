// 2-1단계: Nano + MPU 기울기(roll) → 음 번호 1~5 테스트
// 배선: MPU VCC→5V / GND→GND / SCL→A5 / SDA→A4
// 손등 실측(CENTER 기준): 평평 -8, 왼쪽 끝 123, 오른쪽 끝 -50
#include <Wire.h>

const uint8_t MPU_ADDR = 0x68;

// ---- 여기 숫자만 바꿔서 조절 ----
const float CENTER     = 170.0;  // MPU를 책상에 평평히 뒀을 때의 원래 각도
const float RIGHT_END  = -35.0;  // 오른쪽 (오른쪽은 조금만 돌려도 되게)
const float LEFT_END   =  50.0;  // 왼쪽 (왼쪽은 많이 돌리기 쉬워서 넓게, 한 칸 17도)
const bool  RIGHT_HIGH = true;   // true: 오른쪽으로 갈수록 높은 음 (피아노처럼)
const int   NOTES      = 5;      // 음 개수 (5음 음계)
const float HYST       = 3.0;    // 경계에서 음이 덜덜 떨리지 않게 하는 여유 각도
// --------------------------------

float roll = 0;
int zone = 3;   // 각도 구간 번호 (1 = 오른쪽 끝 구간 ~ NOTES = 왼쪽 끝 구간)
int note = 3;   // 실제 음 번호 (1 = 가장 낮은 음)

void setup() {
  Serial.begin(115200);
  Wire.begin();
  Wire.beginTransmission(MPU_ADDR);
  Wire.write(0x6B);   // 전원 관리 레지스터
  Wire.write(0);      // 잠자기 해제
  if (Wire.endTransmission() != 0) {
    Serial.println("MPU 연결 실패: 선 4개 다시 확인");
    while (1);
  }
  Serial.println("MPU OK");
}

void loop() {
  // 가속도 x, y, z 읽기 (6바이트)
  Wire.beginTransmission(MPU_ADDR);
  Wire.write(0x3B);
  Wire.endTransmission(false);
  Wire.requestFrom(MPU_ADDR, (uint8_t)6);
  uint8_t b[6];
  for (int i = 0; i < 6; i++) b[i] = Wire.read();
  int16_t ay = (b[2] << 8) | b[3];
  int16_t az = (b[4] << 8) | b[5];

  // 기울기 계산 + 부드럽게(흔들림 줄이기)
  float r = atan2((float)ay, (float)az) * 180.0 / PI;
  r -= CENTER;                 // 책상 평평 = 0
  if (r >  180) r -= 360;      // 180 근처에서 튀는 것 막기
  if (r < -180) r += 360;
  roll = roll * 0.8 + r * 0.2;

  // 각도 → 구간 번호 (경계에선 여유 각도만큼 버팀)
  float width = (LEFT_END - RIGHT_END) / NOTES;
  float zoneLow = RIGHT_END + (zone - 1) * width;
  if (roll < zoneLow - HYST || roll > zoneLow + width + HYST) {
    int z = (int)floor((roll - RIGHT_END) / width) + 1;
    zone = constrain(z, 1, NOTES);
  }

  // 구간 → 음 번호
  note = RIGHT_HIGH ? (NOTES + 1 - zone) : zone;

  // 0.1초마다 출력 (시리얼 플로터로도 볼 수 있는 형식)
  static unsigned long last = 0;
  if (millis() - last >= 100) {
    last = millis();
    Serial.print("roll:");
    Serial.print(roll, 1);
    Serial.print(" note:");
    Serial.println(note * 10);  // 그래프에서 잘 보이게 10배
  }
  delay(10);
}
