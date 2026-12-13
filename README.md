# Sistem Monitoring Intensitas Cahaya & Kontrol Lampu Nirkabel (ESP32 + ESP-NOW)

Proyek sistem monitoring intensitas cahaya berbasis **BH1750** dengan arsitektur dua node nirkabel menggunakan **ESP32** sebagai *Transmitter (TX)* dan **ESP32-C3** sebagai *Receiver (RX)*.

## Ringkasan Sistem
- **Transmitter (ESP32):**
  - Membaca intensitas cahaya (Lux) dari sensor **BH1750**.
  - Mengontrol LED simulasi lampu jalan dengan mode **AUTO** (berdasarkan ambang batas Lux) dan **MANUAL** (`ON` / `OFF`).
  - Menyediakan *Web Dashboard* lokal melalui Wi-Fi Access Point (`ESP32_Light_Monitor`) di alamat `http://192.168.4.1`.
  - Mengirimkan paket status cahaya dan lampu secara nirkabel menggunakan protokol **ESP-NOW**.
- **Receiver (ESP32-C3):**
  - Menerima data telemetri dari node TX melalui **ESP-NOW**.
  - Menampilkan nilai Lux, status lampu (`NYALA` / `PADAM`), dan kondisi sistem ke layar **OLED SSD1306 (128x64)**.
  - Menyalakan **LED indikator** (merah, kuning, hijau) dan **buzzer** (via transistor NPN) sesuai kondisi serta transisi status.

## Pinout Hardware

### 1. Transmitter (`transmitter-esp32`)
- **BH1750:** `SDA = GPIO 21`, `SCL = GPIO 22`, `VCC = 3.3V`, `GND = GND`
- **LED Indikator Kirim ESP-NOW:** `GPIO 2`
- **LED Simulasi Lampu Jalan:** `GPIO 25`
- **Wi-Fi AP:** SSID `ESP32_Light_Monitor`

### 2. Receiver (`receiver-esp32c3`)
- **OLED SSD1306 (I2C):** `SDA = GPIO 8`, `SCL = GPIO 9` (alamat `0x3C`)
- **LED Merah (Cahaya > batas tinggi):** `GPIO 4`
- **LED Kuning (Mendung / transisi / manual override):** `GPIO 3`
- **LED Hijau (Lampu jalan TX menyala):** `GPIO 2`
- **Buzzer (via Transistor NPN):** `GPIO 1`

> **Catatan Daya:** Jika menggunakan buzzer 12V, gunakan catu daya eksternal 12V, transistor NPN (seperti 2N2222) dengan resistor basis, serta hubungkan **GND** catu daya eksternal dan **GND** mikrokontroler (*common ground*).

## Cara Menjalankan
1. Buka folder `transmitter-esp32` di **VS Code + PlatformIO**, sesuaikan `broadcastAddress` dengan **MAC Address** ESP32-C3 Receiver, lalu lakukan **Build & Upload**.
2. Buka folder `receiver-esp32c3` di **VS Code + PlatformIO**, lalu lakukan **Build & Upload**.
3. Hubungkan smartphone/laptop ke Wi-Fi `ESP32_Light_Monitor` dan buka `http://192.168.4.1` di browser.

## Catatan Pengujian
- Nilai ambang batas Lux (`BATAS_LAMPU_NYALA`, `BATAS_MENDUNG`, `BATAS_CAHAYA_TINGGI`) dapat disesuaikan pada kode TX sesuai kondisi pencahayaan saat pengujian.
- Jika muncul *brownout* akibat lonjakan arus saat inisialisasi Wi-Fi, pastikan kabel/port USB stabil atau periksa pengaturan daya pada kode TX.
