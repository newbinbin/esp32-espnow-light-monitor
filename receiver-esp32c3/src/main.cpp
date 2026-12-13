#include <Arduino.h>
#include <WiFi.h>
#include <esp_now.h>
#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>

#define SCREEN_WIDTH 128
#define SCREEN_HEIGHT 64
Adafruit_SSD1306 display(SCREEN_WIDTH, SCREEN_HEIGHT, &Wire, -1);

// Pinout khusus ESP32-C3 Receiver
const int ledMerah  = 4; // Cahaya > batas tinggi
const int ledKuning = 3; // Mendung / transisi / manual override
const int ledHijau  = 2; // Lampu jalan di TX menyala
const int buzzerPin = 1; // Kontrol buzzer via transistor NPN

typedef struct struct_message {
  float lux;
  bool lampuNyala;
  bool cahayaTinggi;
  bool mendungAtauTransisi;
  bool manualOverride;
  bool sensorError;
} struct_message;

struct_message incomingData;
volatile bool newPacket = false;

float currentLux = 0.0;
bool lampuTxNyala = false;
bool cahayaTerlaluTinggi = false;
bool kondisiKuning = false;
bool sensorGangguan = false;

// Untuk deteksi transisi agar beep tidak bunyi berulang terus
bool prevHijau = false;
bool prevMerah = false;
unsigned long lastOledUpdate = 0;

void bunyiBeep(int jumlahKali) {
  for (int i = 0; i < jumlahKali; i++) {
    digitalWrite(buzzerPin, HIGH);
    delay(120);
    digitalWrite(buzzerPin, LOW);
    if (i < jumlahKali - 1) {
      delay(120);
    }
  }
}

void OnDataRecv(const uint8_t * mac, const uint8_t *data, int len) {
  if (len == sizeof(incomingData)) {
    memcpy(&incomingData, data, sizeof(incomingData));
    newPacket = true;
  }
}

void gambarOledElegan() {
  display.clearDisplay();
  display.setTextColor(SSD1306_WHITE);

  // Area atas (y = 0..22): Angka Lux besar dan menonjol
  if (sensorGangguan) {
    display.setTextSize(2);
    display.setCursor(0, 3);
    display.print("ERR LUX");
  } else {
    display.setTextSize(2);
    display.setCursor(0, 3);
    if (currentLux >= 1000.0) {
      display.print(currentLux, 0);
    } else {
      display.print(currentLux, 1);
    }

    display.setTextSize(2);
    display.setCursor(92, 3);
    display.print("LUX");
  }

  // Garis pemisah tipis di bawah angka Lux
  display.drawFastHLine(0, 24, SCREEN_WIDTH, SSD1306_WHITE);

  // Area tengah (y = 29): Kondisi lampu menyala / padam dengan indikator kotak
  display.setTextSize(1);
  display.setCursor(0, 29);
  display.print("LAMPU : ");
  if (lampuTxNyala) {
    display.fillRoundRect(50, 27, 42, 11, 3, SSD1306_WHITE);
    display.setTextColor(SSD1306_BLACK);
    display.setCursor(56, 29);
    display.print("NYALA");
    display.setTextColor(SSD1306_WHITE);
  } else {
    display.drawRoundRect(50, 27, 42, 11, 3, SSD1306_WHITE);
    display.setCursor(56, 29);
    display.print("PADAM");
  }

  // Garis pemisah kedua
  display.drawFastHLine(0, 42, SCREEN_WIDTH, SSD1306_WHITE);

  // Area bawah (y = 49): Status ringkas
  display.setCursor(0, 49);
  display.print("STATUS: ");
  if (sensorGangguan) {
    display.print("GANGGUAN");
  } else if (cahayaTerlaluTinggi) {
    display.print("LUX TINGGI");
  } else if (kondisiKuning) {
    display.print("SIANG");
  } else if (lampuTxNyala) {
    display.print("MALAM");
  } else {
    display.print("NORMAL");
  }

  display.display();
}

void setup() {
  pinMode(ledMerah, OUTPUT);
  pinMode(ledKuning, OUTPUT);
  pinMode(ledHijau, OUTPUT);
  pinMode(buzzerPin, OUTPUT);
  digitalWrite(buzzerPin, LOW);

  Serial.begin(115200);

  // I2C khusus ESP32-C3 (SDA = GPIO 8, SCL = GPIO 9)
  Wire.begin(8, 9);
  if (!display.begin(SSD1306_SWITCHCAPVCC, 0x3C)) {
    Serial.println("OLED tidak terdeteksi, cek SDA=8 / SCL=9!");
  }

  display.clearDisplay();
  display.setTextSize(2);
  display.setTextColor(SSD1306_WHITE);
  display.setCursor(6, 14);
  display.println("RX READY");
  display.setTextSize(1);
  display.setCursor(6, 38);
  display.println("Menunggu data TX...");
  display.display();

  WiFi.mode(WIFI_STA);
  if (esp_now_init() == ESP_OK) {
    esp_now_register_recv_cb(OnDataRecv);
  } else {
    Serial.println("Gagal inisialisasi ESP-NOW di RX");
  }
}

void loop() {
  if (newPacket) {
    noInterrupts();
    struct_message copyData = incomingData;
    newPacket = false;
    interrupts();

    currentLux = copyData.lux;
    lampuTxNyala = copyData.lampuNyala;
    cahayaTerlaluTinggi = copyData.cahayaTinggi;
    kondisiKuning = (copyData.mendungAtauTransisi || copyData.manualOverride);
    sensorGangguan = copyData.sensorError;
  }

  // Kontrol LED sesuai logika
  digitalWrite(ledHijau, lampuTxNyala ? HIGH : LOW);
  digitalWrite(ledMerah, cahayaTerlaluTinggi ? HIGH : LOW);
  digitalWrite(ledKuning, kondisiKuning ? HIGH : LOW);

  // Buzzer: 1x saat lampu hijau (lampu TX nyala), 2x saat lampu merah (cahaya tinggi)
  if (lampuTxNyala && !prevHijau) {
    bunyiBeep(1);
  }
  if (cahayaTerlaluTinggi && !prevMerah) {
    bunyiBeep(2);
  }

  prevHijau = lampuTxNyala;
  prevMerah = cahayaTerlaluTinggi;

  // Update layar OLED setiap 250 ms
  if (millis() - lastOledUpdate >= 250) {
    lastOledUpdate = millis();
    gambarOledElegan();
  }
}