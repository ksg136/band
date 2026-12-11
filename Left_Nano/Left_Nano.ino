// 2-3단계: 왼손 밴드 (Arduino Nano)
// - MPU 손 기울기 → 음 번호 1~5
// - 20ms마다 Mega로 데이터 묶음(패킷) 전송
// 배선:
//   MPU  VCC→5V, GND→GND, SCL→A5, SDA→A4
//   Mega 연결(유선): Nano D10 → Mega 19번(RX1), Nano GND → Mega GND
//   (6단계 무선 전환 때는 D10/D11에 HC-05를 꽂으면 같은 코드로 동작)
#include <Wire.h>
#include <SoftwareSerial.h>

SoftwareSerial link(11, 10);   // (받는 핀 RX = D11, 보내는 핀 TX = D10)

const uint8_t MPU_ADDR = 0x68;

// ---- 2-1에서 맞춘 값 ----
const float CENTER     = 170.0;
const float RIGHT_END  = -35.0;
const float LEFT_END   =  50.0;
const bool  RIGHT_HIGH = true;
const int   NOTES      = 5;
const float HYST       = 3.0;
// -------------------------

float roll = 0;
int zone = 3;
int note = 3;

void setup() {
  Serial.begin(115200);   // PC 확인용
  link.begin(9600);       // Mega로 보내는 선 (블루투스 기본 속도와 같게)
  Wire.begin();
  Wire.beginTransmission(MPU_ADDR);
  Wire.write(0x6B);
  Wire.write(0);
  if (Wire.endTransmission() != 0) {
    Serial.println("MPU 연결 실패: 선 4개 다시 확인");
    while (1);
  }
  Serial.println("Left_Nano ready");
}

void readRoll() {
  Wire.beginTransmission(MPU_ADDR);
  Wire.write(0x3B);
  Wire.endTransmission(false);
  Wire.requestFrom(MPU_ADDR, (uint8_t)6);
  uint8_t b[6];
  for (int i = 0; i < 6; i++) b[i] = Wire.read();
  int16_t ay = (b[2] << 8) | b[3];
  int16_t az = (b[4] << 8) | b[5];

  float r = atan2((float)ay, (float)az) * 180.0 / PI;
  r -= CENTER;
  if (r >  180) r -= 360;
  if (r < -180) r += 360;
  roll = roll * 0.8 + r * 0.2;

  float width = (LEFT_END - RIGHT_END) / NOTES;
  float zoneLow = RIGHT_END + (zone - 1) * width;
  if (roll < zoneLow - HYST || roll > zoneLow + width + HYST) {
    int z = (int)floor((roll - RIGHT_END) / width) + 1;
    zone = constrain(z, 1, NOTES);
  }
  note = RIGHT_HIGH ? (NOTES + 1 - zone) : zone;
}

// 패킷 5바이트: [0xAA 시작표시][음 번호][기울기][근육(3단계에서 채움)][확인용 합]
void sendPacket() {
  int8_t r = (int8_t)constrain((int)roll, -127, 127);
  uint8_t emg = 0;
  uint8_t sum = (uint8_t)(note + (uint8_t)r + emg);
  link.write(0xAA);
  link.write((uint8_t)note);
  link.write((uint8_t)r);
  link.write(emg);
  link.write(sum);
}

void loop() {
  readRoll();

  static unsigned long lastSend = 0;
  if (millis() - lastSend >= 20) {      // 1초에 50번
    lastSend = millis();
    sendPacket();
  }

  static unsigned long lastPrint = 0;
  if (millis() - lastPrint >= 100) {
    lastPrint = millis();
    Serial.print("roll:");
    Serial.print(roll, 1);
    Serial.print(" note:");
    Serial.println(note * 10);
  }
  delay(5);
}
