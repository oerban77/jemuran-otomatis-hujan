# Jemuran Otomatis — ESP32 + Sensor Hujan + Servo

Video YouTube (Short): https://youtube.com/shorts/nkLXmrsWVXU

Kamu jemur baju pagi-pagi, siang hujan turun, pulang-pulang bajumu basah lagi. Alat ini yang jaga: sensor hujan basah, ESP32 membaca, servo menarik jemuran masuk sendiri — dan HP kamu langsung dapat notifikasi Telegram — "Hujan! Jemuran sudah masuk."

Kode dari YouTube Short **"Jemuran Otomatis"**.

## Komponen

| Komponen | Keterangan |
|---|---|
| ESP32 DevKit | Board utama (WiFi built-in) |
| Sensor hujan FC-37 / YL-83 | Plat sensor + modul komparator (DO digital, AO analog) |
| Servo SG90 | Menarik tali jemuran masuk / keluar |
| Buzzer aktif 5V | Bunyi sekali saat jemuran masuk |
| LED hijau + LED merah | Indikator kering / hujan |
| Resistor 220 ohm (2x) | Untuk LED |
| Tombol push button | Override manual (tekan = balik posisi jemuran) |
| Catu daya 5V 1A | Untuk servo (eksternal, jangan dari pin 5V ESP32) |

## Skema rangkaian

![Skema rangkaian](schematic.png)

Servo VCC dari catu daya 5V 1A eksternal — GND catu daya dan GND ESP32 disatukan. Sensor hujan VCC 3V3.

## Wiring

| Sensor / komponen | Pin ESP32 |
|---|---|
| Sensor hujan DO | GPIO27 |
| Sensor hujan AO | GPIO34 |
| Sensor hujan VCC | 3V3 |
| Sensor hujan GND | GND |
| Servo (sinyal, kabel oranye) | GPIO25 |
| Servo VCC (kabel merah) | 5V 1A eksternal |
| Servo GND (kabel coklat) | GND |
| Buzzer (+) | GPIO26, (−) GND |
| LED hijau | GPIO32 (lewat 220 ohm ke GND) |
| LED merah | GPIO33 (lewat 220 ohm ke GND) |
| Tombol | GPIO14 (INPUT_PULLUP, ke GND saat ditekan) |

## Cara kerja

1. Sensor hujan DO = LOW saat plat basah. ESP32 membaca DO setiap 200 ms.
2. Hujan harus bertahan **3 detik** berturut-turut (anti false trigger dari gerimis sesaat) → servo ke posisi MASUK (10°), buzzer bunyi sekali, LED merah nyala, Telegram terkirim: *"Hujan! Jemuran sudah masuk."*
3. Kering harus bertahan **10 detik** → servo kembali ke posisi KELUAR (170°), LED hijau nyala, Telegram: *"Hujan reda, jemuran keluar lagi."*
4. Tombol manual: tekan sekali = balik posisi jemuran (masuk ↔ keluar), tanpa menunggu sensor.
5. Kalau WiFi / Telegram gagal, alat tetap jalan normal — cuma notifikasinya yang tidak terkirim.

## Library yang dibutuhkan (Arduino IDE)

Buka **Sketch > Include Library > Manage Libraries**, lalu install:

| Library | Penulis | Versi |
|---|---|---|
| **ESP32Servo** | Kevin Harrington | **3.2.x (WAJIB 3.2.x, bukan 3.0.1)** |
| **UniversalTelegramBot** | Brian Lough | 1.3.0 |
| **ArduinoJson** | Benoit Blanchon | **6.21.x (versi 6, BUKAN 7)** |

> ⚠️ **Penting:** UniversalTelegramBot 1.3.0 hanya cocok dengan ArduinoJson **versi 6**. Kalau terlanjur install ArduinoJson 7, hapus dan install 6.21.5 — kalau tidak, compile akan gagal.
>
> ⚠️ **ESP32Servo wajib 3.2.x** (bukan 3.0.1): versi 3.0.1 **gagal compile** di ESP32 core 3.x/4.x — error `'ledcAttachPin' was not declared in this scope` di `ESP32PWM.cpp` (API LEDC lama sudah dihapus dari core baru). Versi 3.2.1 sudah diperbaiki.
>
> Ketiga library di atas juga sudah disertakan di folder `libraries/` repo ini (file `.zip`) — di Arduino IDE pilih **Sketch > Include Library > Add .ZIP Library**, lalu pilih file zip-nya. Library lain (WiFi, WiFiClientSecure) sudah bawaan board ESP32, tidak perlu install.

Board yang dipakai: **esp32 by Espressif Systems** (install lewat Boards Manager, pilih board "ESP32 Dev Module").

✅ **Sudah dicek compile** (20 Nov 2026, arduino-cli 1.6.0, ESP32 core 4.0.0, ESP32Servo 3.2.1, ArduinoJson 6.21.5): berhasil, sketch 1.086.703 byte (82% flash), RAM 50.956 byte (15%).

## Telegram (opsional)

Isi di `JemuranOtomatis.ino`:

```cpp
#define WIFI_SSID     "NamaWiFiKamu"
#define WIFI_PASSWORD "PasswordWiFiKamu"
#define BOT_TOKEN     "123456:ABC-DEF1234ghIkl-zyx57W2v1u123ew11"
#define CHAT_ID       "123456789"
```

- `BOT_TOKEN`: dari [@BotFather](https://t.me/BotFather) di Telegram.
- `CHAT_ID`: dari [@IDBot](https://t.me/myidbot) atau [@userinfobot](https://t.me/userinfobot).
- Kalau tidak mau pakai Telegram, ubah `#define USE_TELEGRAM 1` menjadi `0` — alat tetap jalan, notifikasi lewat Serial Monitor saja.
