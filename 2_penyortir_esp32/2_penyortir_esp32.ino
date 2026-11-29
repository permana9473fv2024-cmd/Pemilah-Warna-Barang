#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <HTTPClient.h>
#include <ArduinoJson.h>
#include <Wire.h>
#include <Adafruit_TCS34725.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include <ESP32Servo.h>

const char* WIFI_SSID = "NAMA_WIFI";
const char* WIFI_PASS = "PASSWORD_WIFI";
const char* SB_URL = "https://PROJECTID.supabase.co";
const char* SB_ANON = "sb_publishable_XXXX";
const char* DEVICE_KEY = "GANTI_KUNCI_ALAT";

const int PIN_SERVO = 18;
const int PIN_BUZZ = 23;
const int PIN_IN1 = 26;
const int PIN_IN2 = 25;

const int SERVO_REST = 0;
const int SERVO_PUSH = 70;

const unsigned long T_SORTIR = 10000;
const unsigned long T_READ_INTERVAL = 300;
const unsigned long T_CLEAR = 300;

Adafruit_TCS34725 tcs(
  TCS34725_INTEGRATIONTIME_154MS,
  TCS34725_GAIN_4X
);

Adafruit_SSD1306 oled(128, 64, &Wire, -1);
Servo servo;
WiFiClientSecure tls;

bool oledOk = false;
bool tcsOk = false;

volatile bool running = true;
volatile bool servoTest = false;
volatile bool dbOk = false;

struct Evt {
  char warna[8];
  int r, g, b;
};

QueueHandle_t q;

unsigned long tOled = 0;
unsigned long tRead = 0;
unsigned long tCycle = 0;
unsigned long tClear = 0;
unsigned long buzzOff = 0;

int nMerah = 0;
int nBiru = 0;
int nLain = 0;

bool motorOn = false;
bool clearStarted = false;

char warnaNow[8] = "-";

int cr = 0;
int cg = 0;
int cb = 0;
int cc = 0;

enum State {
  STANDBY,
  MOVING,
  WAIT_CLEAR
};

State state = STANDBY;

void motor(bool on) {
  motorOn = on;
  digitalWrite(PIN_IN1, on);
  digitalWrite(PIN_IN2, LOW);
}

void beep(unsigned long ms) {
  digitalWrite(PIN_BUZZ, HIGH);
  buzzOff = millis() + ms;
}

void bacaWarna() {
  if (!tcsOk) {
    strcpy(warnaNow, "error");
    return;
  }

  uint32_t sr = 0;
  uint32_t sg = 0;
  uint32_t sb = 0;
  uint32_t sc = 0;

  const int N = 3;

  for (int i = 0; i < N; i++) {
    uint16_t r, g, b, c;

    tcs.getRawData(&r, &g, &b, &c);

    sr += r;
    sg += g;
    sb += b;
    sc += c;
  }

  cr = sr / N;
  cg = sg / N;
  cb = sb / N;
  cc = sc / N;

  float total = (float)cr + cg + cb;

  if (cc < 600 || total < 1) {
    strcpy(warnaNow, "kosong");
  } else {
    float fr = cr / total;
    float fg = cg / total;
    float fb = cb / total;

    if (fg > fr * 1.15 && fb > fr * 1.10) {
      strcpy(warnaNow, "biru");
    }
    else if (fr > 0.60 &&
             cr > cg * 1.5 &&
             cr > cb * 1.5) {
      strcpy(warnaNow, "merah");
    }
    else {
      strcpy(warnaNow, "kosong");
    }
  }

  Serial.printf(
    "WARNA: R=%d G=%d B=%d C=%d -> %s\n",
    cr, cg, cb, cc, warnaNow
  );
}

void gambarOled() {
  if (!oledOk) return;

  oled.clearDisplay();
  oled.setTextColor(SSD1306_WHITE);

  oled.setTextSize(1);
  oled.setCursor(0, 0);

  if (!running) {
    oled.print("STOP");
  } else if (state == STANDBY) {
    oled.print("SIAP DETEKSI");
  } else if (state == MOVING) {
    oled.print("SORTIR BERJALAN");
  } else {
    oled.print("MENUNGGU KOSONG");
  }

  oled.setCursor(0, 10);
  oled.print(WiFi.status() == WL_CONNECTED ? "WiFi" : "WiFi-");
  oled.print(dbOk ? " DB OK" : " DB-");

  oled.setTextSize(2);

  oled.setCursor(0, 20);
  oled.printf("Merah:%d", nMerah);

  oled.setCursor(0, 39);
  oled.printf("Biru :%d", nBiru);

  oled.setTextSize(1);
  oled.setCursor(0, 57);
  oled.printf("Warna: %s", warnaNow);

  oled.display();
}

bool supa(
  const char* method,
  String path,
  String body,
  String* out = nullptr
) {
  HTTPClient http;

  http.begin(tls, String(SB_URL) + "/rest/v1/" + path);
  http.addHeader("apikey", SB_ANON);

  if (strncmp(SB_ANON, "sb_", 3) != 0) {
    http.addHeader(
      "Authorization",
      String("Bearer ") + SB_ANON
    );
  }

  http.addHeader("x-device-key", DEVICE_KEY);
  http.addHeader("Content-Type", "application/json");
  http.addHeader("Prefer", "return=minimal");

  int code =
    (String(method) == "GET") ? http.GET() :
    (String(method) == "POST") ? http.POST(body) :
    http.PATCH(body);

  if (out && code == 200) {
    *out = http.getString();
  }

  http.end();

  bool ok = code >= 200 && code < 300;
  dbOk = ok;

  if (!ok || String(method) != "GET") {
    Serial.printf(
      "[%s] %s %s -> %d\n",
      ok ? "OK" : "GAGAL",
      method,
      path.c_str(),
      code
    );
  }

  return ok;
}

void netTask(void*) {
  unsigned long tBeat = 0;
  unsigned long tCmd = 0;

  for (;;) {
    if (WiFi.status() != WL_CONNECTED) {
      WiFi.reconnect();
      vTaskDelay(2000);
      continue;
    }

    Evt e;

    while (xQueueReceive(q, &e, 0) == pdTRUE) {
      String j =
        String("{\"warna\":\"") + e.warna +
        "\",\"r\":" + e.r +
        ",\"g\":" + e.g +
        ",\"b\":" + e.b + "}";

      if (!supa("POST", "sortir_log", j)) {
        xQueueSendToFront(q, &e, 0);
        break;
      }
    }

    if (millis() - tCmd > 1500) {
      tCmd = millis();

      String out;

      if (supa(
        "GET",
        "perintah?status=eq.menunggu&order=id.asc&limit=1&select=id,aksi",
        "",
        &out
      )) {
        JsonDocument d;

        if (!deserializeJson(d, out) && d.size() > 0) {
          String aksi = d[0]["aksi"].as<String>();
          long id = d[0]["id"];

          if (aksi == "start") {
            running = true;
          }
          else if (aksi == "stop") {
            running = false;
          }
          else if (aksi == "servo_tes") {
            servoTest = true;
          }

          Serial.println("Perintah dari GUI: " + aksi);

          supa(
            "PATCH",
            "perintah?id=eq." + String(id),
            "{\"status\":\"selesai\"}"
          );
        }
      }
    }

    if (millis() - tBeat > 5000) {
      tBeat = millis();

      String j =
        String("{\"mode\":\"") +
        (running ? "jalan" : "berhenti") +
        "\",\"conveyor_jalan\":" +
        (motorOn ? "true" : "false") + "}";

      supa("PATCH", "status_alat?id=eq.1", j);
    }

    vTaskDelay(100);
  }
}

void mulaiSortir() {
  strcpy(warnaNow, warnaNow);

  tCycle = millis();
  state = MOVING;

  motor(true);

  if (!strcmp(warnaNow, "biru")) {
    servo.write(SERVO_PUSH);
    Serial.println("BIRU: CONVEYOR + SERVO AKTIF 5 DETIK");
  }
  else {
    servo.write(SERVO_REST);
    Serial.println("MERAH: CONVEYOR AKTIF 5 DETIK, SERVO DIAM");
  }
}

void selesaiSortir() {
  motor(false);
  servo.write(SERVO_REST);

  if (!strcmp(warnaNow, "merah")) {
    nMerah++;
  }
  else if (!strcmp(warnaNow, "biru")) {
    nBiru++;
  }

  Evt e;

  strcpy(e.warna, warnaNow);
  e.r = cr;
  e.g = cg;
  e.b = cb;

  if (q != nullptr) {
    if (xQueueSend(q, &e, 0) != pdTRUE) {
      Serial.println("ANTREAN DATABASE PENUH");
    }
  }

  beep(70);

  Serial.printf("TERSORTIR: %s\n", warnaNow);

  state = WAIT_CLEAR;
  clearStarted = false;
}

void setup() {
  Serial.begin(115200);

  pinMode(PIN_BUZZ, OUTPUT);
  pinMode(PIN_IN1, OUTPUT);
  pinMode(PIN_IN2, OUTPUT);

  motor(false);
  digitalWrite(PIN_BUZZ, LOW);

  servo.attach(PIN_SERVO);
  servo.write(SERVO_REST);

  Wire.begin(21, 22);

  oledOk = oled.begin(SSD1306_SWITCHCAPVCC, 0x3C);

  if (oledOk) {
    oled.setRotation(2);
    oled.clearDisplay();
    oled.setTextColor(SSD1306_WHITE);
    oled.setCursor(0, 0);
    oled.println("Menyambung WiFi...");
    oled.display();
  }
  else {
    Serial.println("OLED tidak terdeteksi");
  }

  tcsOk = tcs.begin();

  Serial.println(
    tcsOk ?
    "TCS34725 OK" :
    "TCS34725 TIDAK TERDETEKSI, cek SDA/SCL dan 3V3"
  );

  WiFi.begin(WIFI_SSID, WIFI_PASS);

  unsigned long t0 = millis();

  while (
    WiFi.status() != WL_CONNECTED &&
    millis() - t0 < 20000
  ) {
    delay(500);
    Serial.print(".");
  }

  Serial.println(
    WiFi.status() == WL_CONNECTED ?
    "\nWiFi OK" :
    "\nWiFi gagal, lanjut mode lokal"
  );

  tls.setInsecure();

  q = xQueueCreate(20, sizeof(Evt));

  xTaskCreatePinnedToCore(
    netTask,
    "net",
    16384,
    nullptr,
    1,
    nullptr,
    0
  );

  Serial.println("Sistem sortir otomatis tanpa IR");
  Serial.println("Standby: letakkan barang di bawah TCS34725");

  state = STANDBY;
  motor(false);

  beep(120);
}

void loop() {
  unsigned long now = millis();

  if (buzzOff && now > buzzOff) {
    digitalWrite(PIN_BUZZ, LOW);
    buzzOff = 0;
  }

  if (now - tOled > 300) {
    tOled = now;
    gambarOled();
  }

  if (servoTest) {
    servoTest = false;

    if (state == STANDBY) {
      servo.write(SERVO_PUSH);
      delay(500);
      servo.write(SERVO_REST);
    }
  }

  if (Serial.available()) {
    char ch = Serial.read();

    if (ch == 's') {
      servoTest = true;
    }
  }

  if (!running) {
    motor(false);
    servo.write(SERVO_REST);

    if (state == MOVING) {
      state = WAIT_CLEAR;
      clearStarted = false;
    }

    return;
  }

  if (!tcsOk) {
    motor(false);
    return;
  }

  switch (state) {

    case STANDBY:

      motor(false);

      if (now - tRead >= T_READ_INTERVAL) {
        tRead = now;

        bacaWarna();

        if (
          !strcmp(warnaNow, "merah") ||
          !strcmp(warnaNow, "biru")
        ) {
          mulaiSortir();
        }
      }

      break;

    case MOVING:

      motor(true);

      if (now - tCycle >= T_SORTIR) {
        selesaiSortir();
      }

      break;

    case WAIT_CLEAR:

      motor(false);
      servo.write(SERVO_REST);

      if (now - tRead >= T_READ_INTERVAL) {
        tRead = now;

        bacaWarna();

        if (!strcmp(warnaNow, "kosong")) {
          if (!clearStarted) {
            clearStarted = true;
            tClear = now;
          }

          if (now - tClear >= T_CLEAR) {
            clearStarted = false;
            state = STANDBY;
            strcpy(warnaNow, "-");

            Serial.println("SENSOR KOSONG, SIAP BARANG BERIKUTNYA");
          }
        }
        else {
          clearStarted = false;
        }
      }

      break;
  }
}