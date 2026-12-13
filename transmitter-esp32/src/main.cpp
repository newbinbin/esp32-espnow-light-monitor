#include <Arduino.h>
#include <WiFi.h>
#include <WebServer.h>
#include <Wire.h>
#include <BH1750.h>
#include <esp_now.h>
#include "soc/soc.h"
#include "soc/rtc_cntl_reg.h"

const char* ssid = "ESP32_Light_Monitor";
const char* password = "12345678";

// Pin Hardware TX
const int ledTxKirim = 2;     // Indikator kirim ESP-NOW
const int ledLampuJalan = 25; // Lampu jalan simulasi

// Ambang batas Lux (bisa disesuaikan saat pengujian)
const float BATAS_LAMPU_NYALA = 5.0;     // Di bawah ini lampu jalan mulai menyala
const float BATAS_MENDUNG = 150.0;       // Antara batas lampu - 150 Lux
const float BATAS_CAHAYA_TINGGI = 500.0; // Di atas ini dianggap cahaya terlalu tinggi/terik

enum LampMode { MODE_AUTO, MODE_FORCE_ON, MODE_FORCE_OFF };
LampMode lampMode = MODE_AUTO;

WebServer server(80);
BH1750 lightMeter;

// GANTI DENGAN MAC ADDRESS ESP32 RECEIVER ANDA
uint8_t broadcastAddress[] = {0x48, 0xF6, 0xEE, 0x12, 0x5E, 0x88};

typedef struct struct_message {
  float lux;
  bool lampuNyala;
  bool cahayaTinggi;
  bool mendungAtauTransisi;
  bool manualOverride;
  bool sensorError;
} struct_message;

struct_message myData;
esp_now_peer_info_t peerInfo;

float currentLux = 0.0;
bool sensorOk = false;
bool lampuStatus = false;
unsigned long lastSendTime = 0;

String getKondisiCahaya(float lux, bool ok) {
  if (!ok) return "GANGGUAN SENSOR";
  if (lux < BATAS_LAMPU_NYALA) return "GELAP";
  if (lux <= BATAS_MENDUNG) return "CERAH";
  if (lux > BATAS_CAHAYA_TINGGI) return "TERANG TERIK";
  return "TERANG";
}

void updateLampuJalan() {
  if (lampMode == MODE_FORCE_ON) {
    lampuStatus = true;
  } else if (lampMode == MODE_FORCE_OFF) {
    lampuStatus = false;
  } else {
    if (sensorOk) {
      lampuStatus = (currentLux <= BATAS_LAMPU_NYALA);
    } else {
      lampuStatus = true;
    }
  }
  digitalWrite(ledLampuJalan, lampuStatus ? HIGH : LOW);
}

void handleApiStatus() {
  updateLampuJalan();
  String kondisi = getKondisiCahaya(currentLux, sensorOk);

  String json = "{";
  json += "\"sensorOk\":" + String(sensorOk ? "true" : "false") + ",";
  json += "\"lux\":" + String(currentLux, 1) + ",";
  json += "\"kondisi\":\"" + kondisi + "\",";
  json += "\"lampuNyala\":" + String(lampuStatus ? "true" : "false") + ",";
  json += "\"mode\":\"" + String(lampMode == MODE_AUTO ? "AUTO" : (lampMode == MODE_FORCE_ON ? "ON" : "OFF")) + "\"";
  json += "}";

  server.send(200, "application/json", json);
}

void handleRoot() {
  updateLampuJalan();
  String kondisi = getKondisiCahaya(currentLux, sensorOk);
  bool isForceOn = (lampMode == MODE_FORCE_ON);
  bool isAuto = (lampMode == MODE_AUTO);

  String html = R"rawliteral(
<!DOCTYPE html>
<html lang="id">
<head>
<meta charset="UTF-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<title>Light Monitor TX</title>
<style>
  :root {
    --bg: #0b1120;
    --card: #111827;
    --border: #1e293b;
    --text: #f8fafc;
    --muted: #94a3b8;
    --accent: #38bdf8;
    --amber: #f59e0b;
    --ok: #22c55e;
    --err: #ef4444;
  }
  * { box-sizing: border-box; margin: 0; padding: 0; }
  body {
    font-family: system-ui, -apple-system, Segoe UI, Roboto, sans-serif;
    background: radial-gradient(circle at top, #172554, var(--bg) 65%);
    color: var(--text);
    min-height: 100vh;
    display: flex;
    align-items: center;
    justify-content: center;
    padding: 20px;
  }
  .card {
    width: 100%;
    max-width: 390px;
    background: rgba(17, 24, 39, 0.92);
    border: 1px solid var(--border);
    border-radius: 22px;
    padding: 24px;
    box-shadow: 0 20px 45px rgba(0, 0, 0, 0.45);
  }
  .top {
    display: flex;
    justify-content: space-between;
    align-items: center;
    margin-bottom: 18px;
  }
  .title { font-size: 1rem; font-weight: 700; letter-spacing: 0.3px; }
  .pill {
    font-size: 0.75rem;
    font-weight: 700;
    padding: 5px 10px;
    border-radius: 999px;
    background: rgba(56, 189, 248, 0.14);
    color: var(--accent);
  }
  .pill.on { background: rgba(34, 197, 94, 0.16); color: #4ade80; }
  .pill.off { background: rgba(148, 163, 184, 0.15); color: #cbd5e1; }
  .lux-box {
    background: rgba(15, 23, 42, 0.85);
    border: 1px solid var(--border);
    border-radius: 16px;
    padding: 20px 14px;
    text-align: center;
    margin-bottom: 16px;
  }
  .lux-val {
    font-size: 2.5rem;
    font-weight: 800;
    line-height: 1.1;
    color: var(--accent);
  }
  .lux-val.err { color: var(--err); font-size: 1.45rem; }
  .sub {
    margin-top: 8px;
    font-size: 0.85rem;
    color: var(--muted);
    font-weight: 600;
  }
  .ctrl-box {
    background: rgba(15, 23, 42, 0.65);
    border: 1px solid var(--border);
    border-radius: 16px;
    padding: 16px;
  }
  .ctrl-head {
    display: flex;
    justify-content: space-between;
    align-items: center;
    margin-bottom: 14px;
    font-size: 0.85rem;
    color: var(--muted);
  }
  .mode-tag {
    font-size: 0.72rem;
    font-weight: 700;
    padding: 3px 8px;
    border-radius: 8px;
    background: #1e293b;
    color: #e2e8f0;
  }
  .switch-wrap {
    display: flex;
    align-items: center;
    justify-content: center;
    gap: 14px;
    margin-bottom: 14px;
    transition: opacity 0.2s;
  }
  .switch-wrap.locked {
    opacity: 0.45;
  }
  .lbl { font-size: 0.8rem; font-weight: 700; color: var(--muted); }
  .switch {
    position: relative;
    width: 68px;
    height: 36px;
    display: inline-block;
  }
  .switch input { opacity: 0; width: 0; height: 0; }
  .slider {
    position: absolute;
    inset: 0;
    background: #334155;
    border-radius: 999px;
    cursor: pointer;
    transition: 0.25s;
  }
  .slider:before {
    content: "";
    position: absolute;
    width: 28px;
    height: 28px;
    left: 4px;
    bottom: 4px;
    background: #fff;
    border-radius: 50%;
    transition: 0.25s;
    box-shadow: 0 2px 6px rgba(0,0,0,0.3);
  }
  input:checked + .slider { background: var(--ok); }
  input:checked + .slider:before { transform: translateX(32px); }
  input:disabled + .slider { cursor: not-allowed; }
  .mode-btn {
    width: 100%;
    border: 1px solid #334155;
    background: #1e293b;
    color: var(--text);
    padding: 10px;
    border-radius: 12px;
    font-size: 0.85rem;
    font-weight: 700;
    cursor: pointer;
    transition: 0.2s;
  }
  .mode-btn + .mode-btn {
    margin-top: 8px;
  }
  .mode-btn.active-auto {
    background: rgba(56, 189, 248, 0.18);
    border-color: var(--accent);
    color: var(--accent);
  }
  .mode-btn.active-manual {
    background: rgba(245, 158, 11, 0.18);
    border-color: var(--amber);
    color: #fbbf24;
  }
</style>
</head>
<body>
  <div class="card">
    <div class="top">
      <div class="title">TX LIGHT</div>
      <div id="lampPill" class="pill )rawliteral";
  html += (lampuStatus ? "on\">NYALA" : "off\">PADAM");
  html += R"rawliteral(</div>
    </div>

    <div class="lux-box">
      <div id="luxVal" class="lux-val )rawliteral";
  html += (sensorOk ? "" : "err");
  html += R"rawliteral(">)rawliteral";
  html += (sensorOk ? (String(currentLux, 1) + " lx") : "SENSOR ERROR");
  html += R"rawliteral(</div>
      <div id="kondisiTxt" class="sub">)rawliteral";
  html += kondisi;
  html += R"rawliteral(</div>
    </div>

    <div class="ctrl-box">
      <div class="ctrl-head">
        <span>Kontrol Lampu</span>
        <span id="modeTag" class="mode-tag">)rawliteral";
  html += (isAuto ? "AUTO" : (isForceOn ? "MANUAL (ON)" : "MANUAL (OFF)"));
  html += R"rawliteral(</span>
      </div>

      <div id="switchWrap" class="switch-wrap )rawliteral";
  html += (isAuto ? "locked" : "");
  html += R"rawliteral(">
        <span class="lbl">MATI</span>
        <label class="switch">
          <input id="forceSwitch" type="checkbox" )rawliteral";
  html += (lampuStatus ? "checked " : "");
  html += (isAuto ? "disabled " : "");
  html += R"rawliteral(onchange="geserSwitch(this.checked)">
          <span class="slider"></span>
        </label>
        <span class="lbl">NYALA</span>
      </div>

      <button id="autoBtn" class="mode-btn )rawliteral";
  html += (isAuto ? "active-auto" : "");
  html += R"rawliteral(" onclick="setAuto()">MODE AUTO</button>

      <button id="manualBtn" class="mode-btn )rawliteral";
  html += (!isAuto ? "active-manual" : "");
  html += R"rawliteral(" onclick="setManual()">MODE MANUAL</button>
    </div>
  </div>

<script>
  const sw = document.getElementById("forceSwitch");
  const swWrap = document.getElementById("switchWrap");
  const autoBtn = document.getElementById("autoBtn");
  const manualBtn = document.getElementById("manualBtn");
  const lampPill = document.getElementById("lampPill");
  const luxVal = document.getElementById("luxVal");
  const kondisiTxt = document.getElementById("kondisiTxt");
  const modeTag = document.getElementById("modeTag");

  async function geserSwitch(checked) {
    if (sw.disabled) return;
    await fetch(checked ? "/on" : "/off");
    refreshData();
  }

  async function setAuto() {
    await fetch("/auto");
    refreshData();
  }

  async function setManual() {
    await fetch("/manual");
    refreshData();
  }

  async function refreshData() {
    try {
      const res = await fetch("/api/status");
      const d = await res.json();

      if (d.sensorOk) {
        luxVal.classList.remove("err");
        luxVal.textContent = d.lux.toFixed(1) + " lx";
      } else {
        luxVal.classList.add("err");
        luxVal.textContent = "SENSOR ERROR";
      }

      kondisiTxt.textContent = d.kondisi;

      lampPill.textContent = d.lampuNyala ? "NYALA" : "PADAM";
      lampPill.className = "pill " + (d.lampuNyala ? "on" : "off");

      autoBtn.classList.remove("active-auto");
      manualBtn.classList.remove("active-manual");

      if (d.mode === "AUTO") {
        modeTag.textContent = "AUTO";
        autoBtn.classList.add("active-auto");
        sw.disabled = true;
        swWrap.classList.add("locked");
        sw.checked = d.lampuNyala;
      } else {
        manualBtn.classList.add("active-manual");
        sw.disabled = false;
        swWrap.classList.remove("locked");
        if (d.mode === "ON") {
          modeTag.textContent = "MANUAL (ON)";
          sw.checked = true;
        } else {
          modeTag.textContent = "MANUAL (OFF)";
          sw.checked = false;
        }
      }
    } catch (e) {}
  }

  setInterval(refreshData, 1500);
</script>
</body>
</html>
)rawliteral";

  server.send(200, "text/html", html);
}

void handleOn() {
  lampMode = MODE_FORCE_ON;
  updateLampuJalan();
  server.send(200, "text/plain", "OK");
}

void handleOff() {
  lampMode = MODE_FORCE_OFF;
  updateLampuJalan();
  server.send(200, "text/plain", "OK");
}

void handleAuto() {
  lampMode = MODE_AUTO;
  updateLampuJalan();
  server.send(200, "text/plain", "OK");
}

void handleManual() {
  // Masuk ke mode manual dengan mempertahankan kondisi lampu saat ini
  updateLampuJalan();
  lampMode = lampuStatus ? MODE_FORCE_ON : MODE_FORCE_OFF;
  updateLampuJalan();
  server.send(200, "text/plain", "OK");
}

void setup() {
  WRITE_PERI_REG(RTC_CNTL_BROWN_OUT_REG, 0);
  pinMode(ledTxKirim, OUTPUT);
  pinMode(ledLampuJalan, OUTPUT);
  digitalWrite(ledLampuJalan, LOW);

  Serial.begin(115200);
  delay(500);

  Wire.begin(21, 22);
  sensorOk = lightMeter.begin(BH1750::CONTINUOUS_HIGH_RES_MODE);
  Serial.println(sensorOk ? "Sensor BH1750 OK!" : "BH1750 tidak terdeteksi!");

  WiFi.mode(WIFI_AP_STA);
  WiFi.setTxPower(WIFI_POWER_2dBm);
  delay(300);
  WiFi.softAP(ssid, password, 1);

  if (esp_now_init() == ESP_OK) {
    memcpy(peerInfo.peer_addr, broadcastAddress, 6);
    peerInfo.channel = 1;
    peerInfo.encrypt = false;
    esp_now_add_peer(&peerInfo);
  }

  server.on("/", handleRoot);
  server.on("/api/status", handleApiStatus);
  server.on("/on", handleOn);
  server.on("/off", handleOff);
  server.on("/auto", handleAuto);
  server.on("/manual", handleManual);
  server.begin();

  Serial.print("IP Web TX: ");
  Serial.println(WiFi.softAPIP());
}

void loop() {
  server.handleClient();

  unsigned long now = millis();
  if (now - lastSendTime >= 1000) {
    lastSendTime = now;

    float baca = lightMeter.readLightLevel();
    if (baca < 0) {
      sensorOk = false;
    } else {
      sensorOk = true;
      currentLux = baca;
    }

    updateLampuJalan();

    myData.lux = currentLux;
    myData.lampuNyala = lampuStatus;
    myData.cahayaTinggi = (sensorOk && currentLux > BATAS_CAHAYA_TINGGI);
    myData.mendungAtauTransisi = (!lampuStatus && sensorOk && currentLux <= BATAS_MENDUNG && !myData.cahayaTinggi);
    myData.manualOverride = (lampMode != MODE_AUTO);
    myData.sensorError = !sensorOk;

    esp_now_send(broadcastAddress, (uint8_t *)&myData, sizeof(myData));

    // Kedip singkat indikator kirim tanpa delay panjang
    digitalWrite(ledTxKirim, HIGH);
    delay(30);
    digitalWrite(ledTxKirim, LOW);
  }
}