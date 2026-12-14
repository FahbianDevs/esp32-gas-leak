// Monitoring Gas ESP32 + MQ-2 + DHT22 - Notifikasi dan tombol bungkam buzzer lewat Telegram
// Library: "DHT sensor library" + "Adafruit Unified Sensor" (Adafruit)
//
// Wiring: MQ-2 AO -> R1 10k -> GPIO34 (GPIO34 -> R2 20k -> GND), MQ-2 VCC -> VIN, GND -> GND
//         DHT22 DATA -> GPIO25 (VCC ke 3V3)   Buzzer (+) -> GPIO27   LED merah -> 220 ohm -> GPIO26

#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <HTTPClient.h>
#include <DHT.h>

const char* WIFI_SSID = "[PLACEHOLDER]";
const char* WIFI_PASS = "[PLACEHOLDER]";      // ganti placeholder sebelum upload ke GitHub
const char* BOT_TOKEN = "ISI_TOKEN_BOT"; // dari @BotFather
const char* CHAT_ID   = "ISI_CHAT_ID";   // dari @userinfobot

const int PIN_MQ2 = 34, PIN_DHT = 25, PIN_BUZZER = 27, PIN_LED_MERAH = 26;
const int AMBANG_WASPADA = 1200, AMBANG_BAHAYA = 2000;   // nilai ADC 0-4095

DHT dht(PIN_DHT, DHT22);
WiFiClientSecure klien;
const char* nama[] = {"AMAN", "WASPADA", "BAHAYA"};

int adc = 0, st = 0;          // st: 0 = AMAN, 1 = WASPADA, 2 = BAHAYA
bool muted = false;
long offsetUpdate = 0;
float suhu = NAN, lembap = NAN;

// Ubah teks menjadi format URL
String enc(const String& s) {
  String o; char b[4];
  for (unsigned i = 0; i < s.length(); i++) {
    char c = s[i];
    if (isalnum((unsigned char)c) || c == '-' || c == '_' || c == '.') o += c;
    else { sprintf(b, "%%%02X", (unsigned char)c); o += b; }
  }
  return o;
}

// Ambil teks di balasan Telegram: dari setelah "kunci" sampai karakter "akhir"
String ambil(const String& s, const String& kunci, char akhir) {
  int a = s.indexOf(kunci);
  if (a < 0) return "";
  a += kunci.length();
  return s.substring(a, s.indexOf(akhir, a));
}

// Panggil API Telegram, mengembalikan balasannya ("" jika gagal)
String tg(const String& metode, const String& data) {
  if (WiFi.status() != WL_CONNECTED) return "";
  HTTPClient http;
  http.setReuse(true);
  http.setTimeout(8000);
  http.begin(klien, "https://api.telegram.org/bot" + String(BOT_TOKEN) + "/" + metode);
  http.addHeader("Content-Type", "application/x-www-form-urlencoded");
  int kode = http.POST(data);
  String r = (kode == 200) ? http.getString() : "";
  http.end();
  if (kode != 200) { Serial.printf("Telegram %s: kode %d\n", metode.c_str(), kode); klien.stop(); }
  return r;
}

// Kirim pesan beserta tombol "Bungkam buzzer" dan "Cek status"
void kirim(const String& teks) {
  String tombol = "{\"inline_keyboard\":[[{\"text\":\"🔇 Bungkam buzzer\",\"callback_data\":\"mute\"},"
                  "{\"text\":\"📊 Cek status\",\"callback_data\":\"status\"}]]}";
  tg("sendMessage", "chat_id=" + String(CHAT_ID) + "&text=" + enc(teks) + "&reply_markup=" + enc(tombol));
}

String info() {
  return "Status: " + String(nama[st]) + "\nADC gas: " + String(adc) +
         "\nSuhu: " + String(suhu, 1) + " C\nKelembapan: " + String(lembap, 1) + " %";
}

// Cek tombol/perintah dari Telegram tiap 3 detik
void cekTelegram() {
  static unsigned long t = 0;
  if (millis() - t < 3000) return;
  t = millis();

  String r = tg("getUpdates", "offset=" + String(offsetUpdate) + "&limit=1");
  String id = ambil(r, "\"update_id\":", ',');
  if (id == "") return;
  offsetUpdate = id.toInt() + 1;

  if (ambil(r, "\"chat\":{\"id\":", ',') != CHAT_ID) return;   // hanya layani pemilik

  String aksi = ambil(r, "\"data\":\"", '"');                  // dari tombol
  if (aksi == "") aksi = ambil(r, "\"text\":\"/", '"');        // dari perintah /status, /mute
  int at = aksi.indexOf('@');
  if (at > 0) aksi = aksi.substring(0, at);

  String cb = ambil(r, "\"callback_query\":{\"id\":\"", '"');
  if (cb != "") tg("answerCallbackQuery", "callback_query_id=" + cb);

  if (aksi == "mute") {
    muted = (st != 0);
    digitalWrite(PIN_BUZZER, LOW);   // buzzer langsung berhenti
    kirim(muted ? "🔇 Buzzer dibungkam. Aktif lagi otomatis saat AMAN." : "Tidak ada alarm yang perlu dibungkam.");
  } else if (aksi == "status") {
    kirim(info());
  }
}

void setup() {
  Serial.begin(115200);
  pinMode(PIN_BUZZER, OUTPUT);
  pinMode(PIN_LED_MERAH, OUTPUT);
  analogReadResolution(12);
  analogSetPinAttenuation(PIN_MQ2, ADC_11db);
  dht.begin();
  klien.setInsecure();   // tanpa cek sertifikat, cukup untuk prototipe

  WiFi.begin(WIFI_SSID, WIFI_PASS);
  unsigned long mulai = millis();
  while (WiFi.status() != WL_CONNECTED && millis() - mulai < 15000) delay(500);
  Serial.println(WiFi.status() == WL_CONNECTED ? "WiFi tersambung" : "WiFi gagal, alarm lokal tetap aktif");

  String r = tg("getUpdates", "offset=-1&limit=1");            // abaikan pesan lama
  String id = ambil(r, "\"update_id\":", ',');
  if (id != "") offsetUpdate = id.toInt() + 1;
  kirim("✅ Sistem monitoring gas aktif.\nMQ-2 pemanasan 30 detik.");
}

void loop() {
  if (millis() < 30000) { Serial.println("Pemanasan MQ-2..."); delay(1000); return; }

  // Baca MQ-2 (rata-rata 20 sampel) dan DHT22 (tiap 2 detik)
  long total = 0;
  for (int i = 0; i < 20; i++) { total += analogRead(PIN_MQ2); delay(10); }
  adc = total / 20;

  static unsigned long tDHT = 0;
  if (millis() - tDHT > 2000) {
    tDHT = millis();
    float t = dht.readTemperature(), h = dht.readHumidity();
    if (!isnan(t) && !isnan(h)) { suhu = t; lembap = h; }
  }

  // Tentukan status dan nyalakan alarm lokal
  int baru = (adc >= AMBANG_BAHAYA) ? 2 : (adc >= AMBANG_WASPADA) ? 1 : 0;
  if (baru == 0) muted = false;
  digitalWrite(PIN_BUZZER, !muted && (baru == 2 || (baru == 1 && millis() % 1000 < 200)));
  digitalWrite(PIN_LED_MERAH, baru == 2);

  // Notifikasi Telegram saat status berubah
  if (baru != st) {
    st = baru;
    const char* judul[] = {"✅ Kondisi kembali AMAN.", "⚠️ WASPADA: kadar gas meningkat.", "🚨 BAHAYA! Gas terdeteksi tinggi."};
    kirim(String(judul[st]) + "\n" + info());
  }

  cekTelegram();
  Serial.printf("ADC: %4d | Suhu: %.1f C | Kelembapan: %.1f %% | Status: %s\n", adc, suhu, lembap, nama[st]);
}