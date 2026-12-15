/*
 * Video YouTube (Short): https://youtube.com/shorts/nkLXmrsWVXU
 * Channel: Sagalana — https://www.youtube.com/@sagalana8347
 */

// JemuranOtomatis.ino — Jemuran masuk sendiri saat hujan (ESP32 + sensor hujan + servo)
//
// Cara kerja:
//   Sensor hujan FC-37/YL-83 mendeteksi hujan (DO = LOW saat basah).
//   Kalau hujan bertahan 3 detik -> servo menarik jemuran masuk (di bawah atap),
//   buzzer bunyi 1x, LED merah nyala, Telegram kirim "Hujan! Jemuran sudah masuk."
//   Kalau kering bertahan 10 detik -> servo mengeluarkan jemuran lagi,
//   LED hijau nyala, Telegram kirim "Hujan reda, jemuran keluar lagi."
//   Tombol manual (GPIO14 ke GND) membalik posisi jemuran secara manual.
//
// Pinout:
//   Sensor hujan DO  -> GPIO27 (digital, LOW = hujan)
//   Sensor hujan AO  -> GPIO34 (analog, intensitas hujan, 0..4095)
//   Servo SG90 sinyal -> GPIO25 (posisi: MASUK 10°, KELUAR 170°)
//   Buzzer (aktif HIGH) -> GPIO26
//   LED hijau (kering/keluar) -> GPIO32 (via resistor 220 ohm ke GND)
//   LED merah (hujan/masuk)   -> GPIO33 (via resistor 220 ohm ke GND)
//   Tombol manual -> GPIO14 (INPUT_PULLUP, tekan = LOW)
//   Servo VCC 5V dari catu daya eksternal 5V 1A (GND digabung dengan ESP32).
//   Sensor hujan VCC 3V3.
//
// Library yang dibutuhkan (lihat folder libraries/ atau Arduino Library Manager):
//   ESP32Servo 3.2.1  (servo SG90 — WAJIB 3.2.x, v3.0.1 GAGAL compile di ESP32 core 4.x
//                       karena API lama ledcAttachPin/ledcDetachPin sudah dihapus)
//   UniversalTelegramBot 1.3.0  (hanya bila USE_TELEGRAM = 1)
//   ArduinoJson 6.21.5          (WAJIB v6 — v7 tidak cocok dengan UniversalTelegramBot 1.3.0)
//
// Compile terverifikasi: arduino-cli 1.6.0, ESP32 core 4.0.0, board esp32:esp32:esp32.

#include <Arduino.h>
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <ESP32Servo.h>
#include <UniversalTelegramBot.h>
#include <ArduinoJson.h>

// ===================== KONFIGURASI — ISI DULU =====================
#define USE_TELEGRAM 1          // 1 = kirim notifikasi Telegram, 0 = Serial saja (tanpa library Telegram)
#define WIFI_SSID     "NAMA_WIFI_KAMU"
#define WIFI_PASSWORD "PASSWORD_WIFI_KAMU"
#define BOT_TOKEN     "TOKEN_BOT_TELEGRAM_KAMU"   // dari @BotFather
#define CHAT_ID       "CHAT_ID_KAMU"              // dari @userinfobot (angka, bisa negatif untuk grup)
// ===================================================================

#define PIN_RAIN_DO   27   // digital: LOW = hujan
#define PIN_RAIN_AO   34   // analog: 0..4095, makin kecil makin deras
#define PIN_SERVO     25
#define PIN_BUZZER    26
#define PIN_LED_HIJAU 32
#define PIN_LED_MERAH 33
#define PIN_TOMBOL    14

#define SERVO_MASUK   10   // jemuran ditarik masuk (di bawah atap)
#define SERVO_KELUAR  170  // jemuran dikeluarkan (jemur)
#define HUJAN_TAHAN_MS  3000UL   // hujan harus bertahan 3 dtk baru dianggap hujan
#define KERING_TAHAN_MS 10000UL  // kering harus bertahan 10 dtk baru jemuran keluar lagi

Servo servoJemuran;
WiFiClientSecure client;
UniversalTelegramBot bot(BOT_TOKEN, client);

bool jemuranMasuk = false;   // posisi sekarang: false = keluar (jemur), true = masuk
unsigned long hujanSejak = 0;    // millis saat hujan mulai terdeteksi
unsigned long keringSejak = 0;   // millis saat kering mulai terdeteksi
unsigned long tombolTerakhir = 0;

void kirimTelegram(const String &pesan) {
  if (!USE_TELEGRAM) {
    Serial.println("[Telegram OFF] " + pesan);
    return;
  }
  if (WiFi.status() != WL_CONNECTED) {
    Serial.println("[Telegram] WiFi tidak tersambung, pesan batal: " + pesan);
    return;
  }
  if (bot.sendMessage(CHAT_ID, pesan, "")) {
    Serial.println("[Telegram] terkirim: " + pesan);
  } else {
    Serial.println("[Telegram] GAGAL kirim: " + pesan);
  }
}

void bunyiSekali() {
  digitalWrite(PIN_BUZZER, HIGH);
  delay(200);
  digitalWrite(PIN_BUZZER, LOW);
}

void setJemuranMasuk(bool masuk, const char *alasan) {
  if (masuk == jemuranMasuk) return;
  jemuranMasuk = masuk;
  servoJemuran.write(masuk ? SERVO_MASUK : SERVO_KELUAR);
  digitalWrite(PIN_LED_MERAH, masuk ? HIGH : LOW);
  digitalWrite(PIN_LED_HIJAU, masuk ? LOW : HIGH);
  if (masuk) {
    bunyiSekali();
    Serial.println("HUJAN -> jemuran MASUK.");
    kirimTelegram("Hujan! Jemuran sudah masuk.");
  } else {
    Serial.println("KERING -> jemuran KELUAR.");
    kirimTelegram("Hujan reda, jemuran keluar lagi.");
  }
  Serial.print("Alasan: ");
  Serial.println(alasan);
}

void setup() {
  Serial.begin(115200);
  delay(500);
  Serial.println("\n=== Jemuran Otomatis — ESP32 + Sensor Hujan + Servo ===");

  pinMode(PIN_RAIN_DO, INPUT);
  pinMode(PIN_BUZZER, OUTPUT);
  pinMode(PIN_LED_HIJAU, OUTPUT);
  pinMode(PIN_LED_MERAH, OUTPUT);
  pinMode(PIN_TOMBOL, INPUT_PULLUP);
  digitalWrite(PIN_BUZZER, LOW);

  // Servo mulai di posisi KELUAR (jemur), sesuai posisi awal jemuran.
  servoJemuran.setPeriodHertz(50);
  servoJemuran.attach(PIN_SERVO);
  servoJemuran.write(SERVO_KELUAR);
  digitalWrite(PIN_LED_HIJAU, HIGH);
  digitalWrite(PIN_LED_MERAH, LOW);
  Serial.println("Servo: jemuran KELUAR (posisi jemur).");

#if USE_TELEGRAM
  Serial.print("WiFi: menyambung ke ");
  Serial.println(WIFI_SSID);
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
  client.setInsecure();  // Telegram via HTTPS tanpa verifikasi sertifikat (praktis untuk proyek hobi)
  unsigned long mulai = millis();
  while (WiFi.status() != WL_CONNECTED && millis() - mulai < 20000) {
    delay(500);
    Serial.print(".");
  }
  Serial.println();
  if (WiFi.status() == WL_CONNECTED) {
    Serial.print("WiFi tersambung, IP: ");
    Serial.println(WiFi.localIP());
    kirimTelegram("Jemuran otomatis nyala. Posisi: keluar (jemur).");
  } else {
    Serial.println("WiFi GAGAL tersambung (timeout 20 dtk) — jemuran tetap jalan otomatis, Telegram tidak aktif.");
  }
#else
  Serial.println("Mode Serial saja (USE_TELEGRAM = 0) — tidak perlu WiFi/Telegram.");
#endif
}

void loop() {
  bool hujan = (digitalRead(PIN_RAIN_DO) == LOW);
  int intensitas = analogRead(PIN_RAIN_AO);  // 0..4095, makin kecil = makin deras
  unsigned long sekarang = millis();

  // Tombol manual: tekan sekali = balik posisi jemuran.
  if (digitalRead(PIN_TOMBOL) == LOW && sekarang - tombolTerakhir > 500) {
    tombolTerakhir = sekarang;
    setJemuranMasuk(!jemuranMasuk, "tombol manual");
    hujanSejak = 0;
    keringSejak = 0;
  }

  // Logika hujan/kering dengan debounce waktu (anti picu palsu karena cipratan).
  if (hujan) {
    if (hujanSejak == 0) hujanSejak = sekarang;
    keringSejak = 0;
    if (!jemuranMasuk && sekarang - hujanSejak >= HUJAN_TAHAN_MS) {
      setJemuranMasuk(true, "hujan 3 detik");
    }
  } else {
    if (keringSejak == 0) keringSejak = sekarang;
    hujanSejak = 0;
    if (jemuranMasuk && sekarang - keringSejak >= KERING_TAHAN_MS) {
      setJemuranMasuk(false, "kering 10 detik");
    }
  }

  // Status berkala ke Serial Monitor (tiap 5 detik).
  static unsigned long logTerakhir = 0;
  if (sekarang - logTerakhir >= 5000) {
    logTerakhir = sekarang;
    Serial.print(hujan ? "HUJAN" : "kering");
    Serial.print(" | intensitas AO: ");
    Serial.print(intensitas);
    Serial.print(" | jemuran: ");
    Serial.println(jemuranMasuk ? "MASUK" : "KELUAR");
  }

  delay(100);
}
