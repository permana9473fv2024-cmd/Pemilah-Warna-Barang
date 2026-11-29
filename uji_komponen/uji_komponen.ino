// ===== UJI KOMPONEN satu per satu (Serial Monitor 115200, kirim 1 huruf) =====
// m = motor conveyor nyala/mati   i = baca IR 5 detik   s = servo tes
// c = baca warna 5x               b = buzzer           o = OLED tes
// Library: Adafruit TCS34725, Adafruit SSD1306, Adafruit GFX, ESP32Servo
#include <Wire.h>
#include <Adafruit_TCS34725.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include <ESP32Servo.h>

const int PIN_IR1 = 27, PIN_SERVO = 18, PIN_BUZZ = 23, PIN_IN1 = 26, PIN_IN2 = 25;
const int SERVO_REST = 0, SERVO_PUSH = 70;
Adafruit_TCS34725 tcs(TCS34725_INTEGRATIONTIME_154MS, TCS34725_GAIN_4X);
Adafruit_SSD1306 oled(128, 64, &Wire, -1);
Servo servo; bool motorOn = false, tcsOk = false, oledOk = false;

void setup() {
  Serial.begin(115200);
  pinMode(PIN_IR1, INPUT); pinMode(PIN_BUZZ, OUTPUT); pinMode(PIN_IN1, OUTPUT); pinMode(PIN_IN2, OUTPUT);
  digitalWrite(PIN_IN1, LOW); digitalWrite(PIN_IN2, LOW);
  servo.attach(PIN_SERVO); servo.write(SERVO_REST);
  Wire.begin(21, 22);
  Serial.println("\n== Scan I2C ==");
  for (byte a = 1; a < 127; a++) { Wire.beginTransmission(a); if (!Wire.endTransmission()) Serial.printf("Ditemukan: 0x%02X\n", a); }
  Serial.println("(harus ada 0x29 = TCS34725 dan 0x3C = OLED)");
  tcsOk = tcs.begin(); oledOk = oled.begin(SSD1306_SWITCHCAPVCC, 0x3C);
  Serial.printf("TCS34725: %s | OLED: %s\n", tcsOk ? "OK" : "TIDAK ADA", oledOk ? "OK" : "TIDAK ADA");
  Serial.println("Kirim huruf: m i s c b o");
}

void loop() {
  if (!Serial.available()) return;
  char c = Serial.read();
  if (c == 'm') { motorOn = !motorOn; digitalWrite(PIN_IN1, motorOn); digitalWrite(PIN_IN2, LOW); Serial.println(motorOn ? "Motor NYALA (arah terbalik? tukar kabel motor)" : "Motor MATI"); }
  else if (c == 'i') { Serial.println("Dekatkan/jauhkan benda ke IR..."); unsigned long t = millis(); while (millis() - t < 5000) { Serial.println(digitalRead(PIN_IR1) == LOW ? "IR: ADA BENDA" : "IR: kosong"); delay(300); } }
  else if (c == 's') { Serial.println("Servo dorong..."); servo.write(SERVO_PUSH); delay(800); servo.write(SERVO_REST); Serial.println("Servo kembali"); }
  else if (c == 'c') { if (!tcsOk) { Serial.println("TCS34725 tidak terdeteksi"); return; }
    for (int i = 0; i < 5; i++) { uint16_t r, g, b, cl; tcs.getRawData(&r, &g, &b, &cl); Serial.printf("R=%u G=%u B=%u C=%u\n", r, g, b, cl); delay(300); } }
  else if (c == 'b') { digitalWrite(PIN_BUZZ, HIGH); delay(200); digitalWrite(PIN_BUZZ, LOW); Serial.println("Buzzer bip"); }
  else if (c == 'o') { if (!oledOk) { Serial.println("OLED tidak terdeteksi"); return; }
    oled.clearDisplay(); oled.setTextColor(SSD1306_WHITE); oled.setTextSize(2); oled.setCursor(0, 10); oled.println("OLED OK"); oled.display(); Serial.println("OLED tampil"); }
}
