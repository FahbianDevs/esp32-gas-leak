# Sistem Monitoring Kebocoran Gas ESP32

Dokumentasi ini menjelaskan cara kerja, pemasangan, konfigurasi, dan pengoperasian sistem pemantauan kebocoran gas berbasis ESP32 dengan sensor MQ-2 dan DHT22. Sistem dapat mengirim status melalui Telegram serta menerima perintah dan tombol untuk membungkam alarm buzzer.

## 1. Ringkasan Sistem

Sistem membaca konsentrasi gas relatif melalui sensor MQ-2, suhu dan kelembapan melalui DHT22, lalu menentukan kondisi menjadi:

| Status  |                          Kondisi ADC MQ-2 | Tindakan lokal                      | Notifikasi                             |
| ------- | ----------------------------------------: | ----------------------------------- | -------------------------------------- |
| AMAN    |                        `< AMBANG_WASPADA` | Buzzer dan LED mati                 | Dikirim saat status berubah ke AMAN    |
| WASPADA | `>= AMBANG_WASPADA` dan `< AMBANG_BAHAYA` | Buzzer berbunyi 200 ms tiap 1 detik | Dikirim saat status berubah ke WASPADA |
| BAHAYA  |                        `>= AMBANG_BAHAYA` | Buzzer berbunyi terus-menerus       | Dikirim saat status berubah ke BAHAYA  |

Nilai bawaan kode adalah:

- `AMBANG_WASPADA = 1200`
- `AMBANG_BAHAYA = 2000`
- Resolusi ADC = 12 bit, nilai teoritis `0–4095`

Nilai ambang ini perlu dikalibrasi karena hasil MQ-2 dipengaruhi jenis gas, tegangan, suhu, kelembapan, umur sensor, dan lama pemanasan.

## 2. Komponen dan Kebutuhan

- Board ESP32
- Sensor MQ-2
- Sensor DHT22
- Buzzer aktif atau pasif
- LED merah
- Resistor LED sekitar `220 Ω`
- Resistor pembagi tegangan MQ-2: `10 kΩ` dan `20 kΩ`
- Kabel jumper dan breadboard
- Arduino IDE atau VS Code dengan ekstensi Arduino/PlatformIO
- Akses Wi-Fi
- Bot Telegram

DHT22 membutuhkan tegangan `3.3 V`, sedangkan MQ-2 memiliki modul yang umumnya dapat diberi tegangan `5 V` atau tegangan yang sesuai modul. Jangan beri DHT22 tegangan 5 V secara langsung.

## 3. Instalasi Library

Pada Arduino IDE, instal library berikut melalui **Tools > Manage Libraries**:

- `DHT sensor library` oleh Adafruit
- `Adafruit Unified Sensor` oleh Adafruit

Library ESP32 untuk Wi-Fi dan HTTP sudah disediakan oleh board package ESP32.

Tambahkan board ESP32 melalui Board Manager apabila belum tersedia.

## 4. Diagram Koneksi

```text
ESP32                  MQ-2
GPIO34 ---------------- Keluaran pembagi tegangan dari AO
3.3V atau 5V --------- VCC sesuai modul MQ-2
GND ------------------- GND

ESP32                  DHT22
GPIO25 ---------------- DATA
3.3V ------------------ VCC
GND ------------------- GND

ESP32                  Keluaran Lokal
GPIO27 ---------------- Buzzer (+)
GND ------------------- Buzzer (-)
GPIO26 ----[220 Ω]----- LED merah (+)
GND ------------------- LED merah (-)
```

### 4.1 Pembagi Tegangan MQ-2

MQ-2 diharapkan membaca sinyal analog dari output AO melalui pembagi tegangan agar tidak melebihi batas tegangan input ESP32:

```text
AO MQ-2 ---- R1 10 kΩ ---- GPIO34 ---- R2 20 kΩ ---- GND
```

Jika tegangan AO maksimum `5 V`, pembagi menghasilkan sekitar `5 V × 20 kΩ / (10 kΩ + 20 kΩ) = 3.33 V` pada GPIO34.

Konfigurasi ini berguna sebagai perlindungan untuk ESP32 karena pin ADC GPIO34 umumnya adalah pin 3.3 V yang sensitif terhadap tegangan tinggi. Pastikan orientasi pembagi dan tegangan modul tidak melampaui spesifikasi board yang digunakan.

### 4.2 Catatan Buzzer dan LED

Kode mengirim `LOW` untuk mematikan buzzer. Ini sesuai untuk buzzer aktif low atau modul buzzer yang aktif saat diaktifkan ke logika tinggi/rendah sesuai modulnya. Untuk relay atau buzzer pasif yang memerlukan arus besar, jangan hubungkan langsung ke ESP32; gunakan transistor atau modul driver yang sesuai.

## 5. Konfigurasi

Ubah konfigurasi pada bagian atas `main.ino`:

```cpp
const char* WIFI_SSID = "NAMA_WIFI_ANDA";
const char* WIFI_PASS = "PASSWORD_WIFI_ANDA";
const char* BOT_TOKEN = "TOKEN_BOT_TELEGRAM";
const char* CHAT_ID = "CHAT_ID_TELEGRAM_ANDA";
```

Nilai berikut dapat disesuaikan:

```cpp
const int PIN_MQ2 = 34;
const int PIN_DHT = 25;
const int PIN_BUZZER = 27;
const int PIN_LED_MERAH = 26;
const int AMBANG_WASPADA = 1200;
const int AMBANG_BAHAYA = 2000;
```

Jangan menyimpan token, password Wi-Fi, atau token produksi dalam repositori publik. Gunakan file konfigurasi terpisah yang tidak dilacak Git atau buat ulang konfigurasi pada perangkat sebelum upload.

## 6. Menyiapkan Bot Telegram

1. Cari `@BotFather` pada Telegram.
2. Jalankan perintah `/newbot` dan ikuti petunjuknya.
3. Salin token bot yang diberikan.
4. Cari `@userinfobot` atau bot lain yang dapat menampilkan user ID.
5. Kirim pesan apa pun ke bot yang baru dibuat agar bot dapat menerima update.
6. Masukkan token dan chat ID ke kode.

Chat ID digunakan sebagai pembatas agar hanya pemilik yang dapat mengoperasikan perintah dan tombol sistem.

## 7. Cara Kerja Program

### 7.1 Inisialisasi

Fungsi `setup()` melakukan:

1. Memulai Serial Monitor pada `115200 baud`.
2. Mengatur mode pin buzzer dan LED sebagai output.
3. Mengatur resolusi ADC menjadi 12 bit.
4. Mengatur attenuasi ADC GPIO34 menjadi `ADC_11db`.
5. Memulai sensor DHT22.
6. Menonaktifkan pemeriksaan sertifikat pada `WiFiClientSecure` untuk kebutuhan prototipe.
7. Mencoba menghubungkan ESP32 ke Wi-Fi selama maksimal 15 detik.
8. Mengabaikan update Telegram lama dengan mengambil update terakhir.
9. Mengirim pesan bahwa sistem telah aktif beserta masa pemanasan 30 detik.

### 7.2 Pemanasan MQ-2

MQ-2 membutuhkan pemanasan agar pembacaan stabil. Selama 30 detik pertama setelah boot, kode hanya menampilkan:

```text
Pemanasan MQ-2...
```

Alarm otomatis dan pembacaan status normal dimulai setelah masa pemanasan selesai.

### 7.3 Pembacaan Sensor

Pembacaan MQ-2 dilakukan sebanyak 20 sampel dengan jeda 10 ms. Nilai akhir adalah rata-rata:

```cpp
adc = total / 20;
```

Rata-rata membantu mengurangi noise pembacaan. Pembacaan DHT22 dilakukan tiap lebih dari 2 detik. Jika pembacaan suhu atau kelembapan gagal, nilai lama tidak diperbarui.

### 7.4 Penentuan Status

Urutan logika status:

```text
ADC >= 2000  -> BAHAYA
ADC >= 1200  -> WASPADA
ADC lain     -> AMAN
```

Ketika kembali ke AMAN, variabel `muted` otomatis diaktifkan kembali menjadi `false`, sehingga alarm dapat aktif lagi pada kejadian berikutnya.

### 7.5 Alarm Lokal

- **AMAN:** buzzer mati dan LED merah mati.
- **WASPADA:** buzzer aktif selama kurang lebih 200 ms setiap 1 detik.
- **BAHAYA:** buzzer aktif terus-menerus.
- **LED merah:** menyala hanya pada status BAHAYA.

## 8. Integrasi Telegram

### 8.1 Notifikasi Otomatis

Notifikasi dikirim hanya saat status berubah dari AMAN/WASPADA/BAHAYA. Pesan berisi:

- Status
- Nilai ADC gas
- Suhu
- Kelembapan

Setiap pesan memiliki dua tombol:

- `🔇 Bungkam buzzer`
- `📊 Cek status`

### 8.2 Perintah dan Tombol

Kode memeriksa Telegram setiap 3 detik. Perintah atau tombol yang didukung:

| Input                                | Fungsi                                                   |
| ------------------------------------ | -------------------------------------------------------- |
| Tombol `Bungkam buzzer` atau `/mute` | Membungkam buzzer jika sedang AMAN, WASPADA, atau BAHAYA |
| Tombol `Cek status` atau `/status`   | Mengirim status terkini                                  |

Perintah bot dapat ditulis sebagai `/mute@NamaBot` atau `/status@NamaBot`; kode menghapus nama bot dari belakang perintah sebelum membandingkannya.

### 8.3 Pembungkaman Alarm

Variabel `muted` hanya bernilai `true` pada saat pengguna membungkam saat kondisi tidak AMAN. Ketika status kembali AMAN, `muted` dihapus otomatis dan alarm siap aktif kembali.

Nilai `muted = (st != 0)` tidak langsung menonaktifkan alarm saat sensor masih WASPADA atau BAHAYA; `digitalWrite(PIN_BUZZER, LOW)` langsung mematikan buzzer, dan LED serta pembacaan sensor tetap aktif.

## 9. Serial Monitor

Gunakan baud rate `115200` untuk melihat log. Contoh keluaran:

```text
WiFi tersambung
ADC:  842 | Suhu: 28.4 C | Kelembapan: 72.1 % | Status: AMAN
ADC: 1540 | Suhu: 28.6 C | Kelembapan: 71.8 % | Status: WASPADA
ADC: 2145 | Suhu: 28.9 C | Kelembapan: 71.2 % | Status: BAHAYA
```

Pesan kegagalan Telegram ditulis sebagai:

```text
Telegram <metode>: kode <kode HTTP>
```

## 10. Upload dan Pengujian

1. Hubungkan ESP32 ke komputer.
2. Isi kredensial Wi-Fi dan Telegram pada `main.ino`.
3. Pilih board ESP32 yang sesuai pada Arduino IDE.
4. Pilih port COM ESP32.
5. Upload `main.ino`.
6. Buka Serial Monitor pada baud `115200`.
7. Tunggu ESP32 tersambung ke Wi-Fi.
8. Pastikan pesan `Sistem monitoring gas aktif` diterima melalui Telegram.
9. Tunggu minimal 30 detik pemanasan.
10. Uji respons alarm pada sumber gas yang aman sesuai prosedur keamanan laboratorium.

### 10.1 Kalibrasi MQ-2

Caranya:

1. Letakkan sensor di ruangan bersih dan stabil tanpa sumber gas.
2. Tunggu pemanasan MQ-2 minimal 30 detik, lebih lama bila diperlukan.
3. Catat nilai ADC selama beberapa menit.
4. Tetapkan ambang WASPADA sedikit di atas nilai baseline normal.
5. Tetapkan ambang BAHAYA secara konservatif agar tidak terlalu lambat memberikan alarm.
6. Uji setiap perubahan dengan sumber gas yang aman dan lakukan pengujian berulang.

Contoh pengujian lokal:

```text
Baseline bersih       : sekitar 700–900
Mulai WASPADA         : 1200
Mulai BAHAYA          : 2000
```

Nilai tersebut bukan acuan universal. Kalibrasi aktual harus ditentukan untuk sensor, lokasi, dan jenis gas spesifik.

## 11. Troubleshooting

### Wi-Fi tidak tersambung

- Periksa nama dan password Wi-Fi.
- Pastikan jaringan mendukung ESP32 pada frekuensi yang tersedia.
- Dekatkan ESP32 dengan access point.
- Periksa bahwa Wi-Fi bukan jaringan portal yang memerlukan login browser.

### Buzzer atau LED tidak bekerja

- Periksa pin GPIO dan polaritas LED.
- Pastikan LED memiliki resistor seri.
- Pastikan buzzer sesuai dengan logika kode.
- Untuk buzzer bertegangan lebih tinggi, gunakan driver transistor atau relay yang sesuai.

### Pembacaan ADC selalu tinggi atau rendah

- Pastikan pembagi tegangan terpasang dengan benar.
- Periksa orientasi MQ-2 AO ke R1 lalu R2 ke GND.
- Pastikan sensor sudah dipanaskan.
- Periksa sensor MQ-2 dan koneksi kabel GND/VCC.
- Lakukan kalibrasi ulang ambang.

### DHT22 menampilkan `nan`

- Periksa sambungan DATA ke GPIO25.
- Pastikan DHT22 diberi 3.3 V dan GND.
- Tambahkan resistor pull-up sekitar `10 kΩ` dari DATA ke 3.3 V jika diperlukan.
- Jangan membaca DHT22 terlalu sering; kode membatasinya menjadi minimal 2 detik sekali.

### Pesan Telegram tidak masuk

- Periksa token bot dan chat ID.
- Pastikan ESP32 tersambung ke Wi-Fi.
- Pastikan bot dapat mengirim pesan ke chat tersebut.
- Periksa Serial Monitor untuk kode HTTP Telegram.
- Pastikan pembaca update tidak mendapat kesalahan server atau koneksi SSL.

## 12. Struktur Kode

| Fungsi          | Tanggung jawab                                                                    |
| --------------- | --------------------------------------------------------------------------------- |
| `enc()`         | Mengubah teks menjadi format URL percent-encoding                                 |
| `ambil()`       | Mengambil nilai JSON sederhana berdasarkan kunci dan karakter akhir               |
| `tg()`          | Mengirim permintaan HTTP POST ke API Telegram                                     |
| `kirim()`       | Mengirim pesan Telegram beserta tombol inline                                     |
| `info()`        | Membentuk ringkasan status, ADC, suhu, dan kelembapan                             |
| `cekTelegram()` | Memeriksa update Telegram setiap 3 detik dan menjalankan perintah                 |
| `setup()`       | Inisialisasi pin, sensor, Wi-Fi, dan offset Telegram                              |
| `loop()`        | Membaca sensor, menentukan status, mengoperasikan alarm, dan memperbarui Telegram |

## 13. Daftar Konstanta dan Variabel Utama

| Nama             | Tipe          | Fungsi                                                         |
| ---------------- | ------------- | -------------------------------------------------------------- |
| `WIFI_SSID`      | `const char*` | Nama jaringan Wi-Fi                                            |
| `WIFI_PASS`      | `const char*` | Password Wi-Fi                                                 |
| `BOT_TOKEN`      | `const char*` | Token Telegram Bot API                                         |
| `CHAT_ID`        | `const char*` | Chat ID pemilik yang berhak mengontrol bot                     |
| `PIN_MQ2`        | `const int`   | Pin ADC MQ-2                                                   |
| `PIN_DHT`        | `const int`   | Pin data DHT22                                                 |
| `PIN_BUZZER`     | `const int`   | Pin output buzzer                                              |
| `PIN_LED_MERAH`  | `const int`   | Pin output LED merah                                           |
| `AMBANG_WASPADA` | `const int`   | Batas masuk status WASPADA                                     |
| `AMBANG_BAHAYA`  | `const int`   | Batas masuk status BAHAYA                                      |
| `adc`            | `int`         | Nilai rata-rata MQ-2                                           |
| `st`             | `int`         | Status saat ini: 0 AMAN, 1 WASPADA, 2 BAHAYA                   |
| `muted`          | `bool`        | Penanda alarm buzzer dibungkam                                 |
| `offsetUpdate`   | `long`        | Offset update Telegram agar pesan lama tidak diproses berulang |
| `suhu`           | `float`       | Suhu terakhir yang berhasil dibaca                             |
| `lembap`         | `float`       | Kelembapan terakhir yang berhasil dibaca                       |

## 14. Alur Eksekusi

```mermaid
flowchart TD
    A[Mulai] --> B[Inisialisasi pin, ADC, dan DHT22]
    B --> C[Koneksi Wi-Fi]
    C --> D[Reset offset Telegram]
    D --> E[Pemanasan MQ-2 selama 30 detik]
    E --> F[Baca 20 sampel MQ-2]
    F --> G[Baca DHT22 tiap 2 detik]
    G --> H{Nilai ADC}
    H -->|>= 2000| I[Status BAHAYA]
    H -->|>= 1200| J[Status WASPADA]
    H -->|< 1200| K[Status AMAN]
    I --> L[Aktifkan alarm dan LED]
    J --> M[Buzzer berkedip]
    K --> N[Matikan alarm dan reset muted]
    L --> O{Status berubah?}
    M --> O
    N --> O
    O -->|Ya| P[Kirim notifikasi Telegram]
    O -->|Tidak| Q[Periksa Telegram]
    P --> Q
    Q --> R[Cetak hasil Serial]
    R --> F
```

## 15. Batasan dan Keamanan

- MQ-2 adalah sensor berbasis perubahan resistansi yang memberikan indikasi relatif, bukan alat ukur konsentrasi gas yang terkalibrasi.
- Sistem ini tidak boleh menjadi satu-satunya perlindungan dari kebocoran gas.
- Gunakan detektor gas profesional yang memenuhi standar sesuai peruntukan instalasi.
- Jangan menguji sensor dengan gas mudah terbakar secara sembarangan.
- Saat ada dugaan kebocoran gas, matikan sumber api, ventilasi area, dan hubungi layanan darurat sesuai prosedur keselamatan setempat.
- `klien.setInsecure()` menonaktifkan pemeriksaan sertifikat. Untuk penggunaan permanen, gunakan verifikasi sertifikat Telegram atau sertifikat/pin yang aman.
- Parser Telegram dibuat sederhana dengan pencarian teks; respons API yang berubah format dapat memerlukan pembaruan kode.

## 16. Pengembangan Selanjutnya

Pengembangan yang disarankan:

- Menyimpan Wi-Fi dan token pada SPIFFS, Preferences, atau konfigurasi terenkripsi.
- Menambahkan konfirmasi sertifikat TLS yang aman.
- Parsing respons Telegram menggunakan library JSON.
- Menambahkan hysteresis agar status tidak bolak-balik di dekat ambang.
- Menyimpan riwayat pembacaan sensor ke SD card atau database.
- Menambahkan dashboard web lokal atau IoT platform.
- Menambah sensor konsentrasi gas yang sesuai standar untuk deteksi yang lebih akurat.
- Menambahkan deep sleep atau watchdog untuk stabilitas perangkat jangka panjang.
