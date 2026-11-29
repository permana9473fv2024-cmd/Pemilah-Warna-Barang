# Penyortir Warna Conveyor Berbasis IoT

Sistem ESP32 + conveyor mini untuk memilah benda merah dan biru. Sensor TCS34725 membaca warna, conveyor bergerak selama 5 detik setelah warna dikenali, dan servo mendorong benda biru. Hasil sortir dikirim ke Supabase dan ditampilkan di dashboard.

## Alur sistem terbaru

1. Sistem diaktifkan melalui tombol Start dashboard. Conveyor tetap berhenti saat standby.
2. Letakkan satu benda tepat di bawah sensor warna TCS34725.
3. ESP32 membaca warna secara otomatis. Sensor IR tidak digunakan.
4. Jika terdeteksi merah atau biru, pembacaan warna dihentikan selama siklus sortir 5 detik.
5. Conveyor bergerak selama 5 detik. Untuk benda biru, servo bergerak ke posisi dorong secara bersamaan selama 5 detik. Untuk merah, servo tetap di posisi istirahat.
6. Setelah 5 detik, conveyor berhenti dan servo kembali ke posisi istirahat.
7. ESP32 menunggu sensor membaca kondisi kosong sebelum kembali ke standby dan menerima benda berikutnya.

**Catatan:** TCS34725 adalah sensor warna, bukan sensor keberadaan benda. Kode menggunakan nilai clear (C) dan `AMBANG_KOSONG` sebagai perkiraan area kosong. Nilai ambang harus dikalibrasi berdasarkan jarak sensor, pencahayaan, dan benda yang digunakan. Sistem diasumsikan diberi satu benda setiap siklus.

## Struktur folder

| File / folder | Fungsi |
|---|---|
| `setup_tabel.sql` | Membuat tabel, trigger, view, dan RLS Supabase |
| `config.example.json` | Contoh konfigurasi: URL, publishable key, dan kunci alat untuk skrip Python |
| `umum.py` | Fungsi bersama REST API Supabase |
| `perangkat_simulasi.py` | Simulator siklus sortir tanpa hardware |
| `subscriber_supabase.py` | Pemantau data, perintah, dan status alat |
| `uji_rls.py` | Pengujian otomatis RLS |
| `backup.py` | Cadangan tabel ke folder backup |
| `dashboard.html` | Dashboard kontrol, status, grafik, dan riwayat |
| `perangkat_esp32/penyortir_esp32.ino` | Firmware ESP32 terbaru tanpa sensor IR |
| `perangkat_esp32/uji_komponen.ino` | Pengujian komponen satu per satu |
| `skematik_penyortir.png`, `3D/` | Skema dan model mekanik |
| `Uji dan hasilnya/` | Panduan dan lembar pengujian |

## Pin ESP32

| Komponen | Pin ESP32 |
|---|---:|
| TCS34725 SDA / SCL | GPIO 21 / GPIO 22 |
| OLED SDA / SCL | GPIO 21 / GPIO 22 |
| Servo | GPIO 18 |
| Buzzer | GPIO 23 |
| L298N IN1 / IN2 | GPIO 26 / GPIO 25 |

Sensor IR tidak dipakai pada firmware terbaru. Firmware ini menggunakan satu motor conveyor; kanal motor kedua tidak digunakan.

## Menjalankan sistem

1. Buat project Supabase dan jalankan `setup_tabel.sql`. Sebelum dijalankan, ganti `GANTI_KUNCI_ALAT` pada fungsi `is_device()` dengan kunci alat milikmu; nilainya harus sama dengan `DEVICE_KEY` pada firmware. Jika tabel sudah pernah dibuat, jalankan hanya `perbaikan_supabase.sql` di SQL Editor.
2. Salin `config.example.json` menjadi `config.json`, lalu isi untuk skrip Python (`config.json` tidak ikut di-commit).
3. Jalankan `pip install -r requirements.txt`.
4. Buka `dashboard.html`, masuk ke Pengaturan Supabase, isi Project URL dan publishable key, lalu pilih Pakai data asli. Jika tulisan Mode simulasi masih muncul, dashboard belum tersambung ke project Supabase.
5. Isi WiFi, Supabase URL, publishable key, dan device key di bagian konfigurasi `perangkat_esp32/penyortir_esp32.ino`, lalu upload ke ESP32.
6. Pastikan simulator dihentikan ketika ESP32 asli sedang mengirim data.
7. Uji RLS dengan `python uji_rls.py`.

## Fungsi tombol dashboard

- **Start:** mengaktifkan deteksi otomatis. Conveyor tidak langsung berputar; conveyor hanya bergerak setelah warna merah/biru terdeteksi.
- **Stop:** menonaktifkan sistem dan menghentikan conveyor.
- **Tes servo:** pengujian manual servo, bukan bagian dari siklus sortir otomatis.

## Tabel Supabase

| Tabel | Fungsi |
|---|---|
| `sortir_log` | Catatan warna dan nilai RGB setiap siklus selesai |
| `perintah` | Perintah Start, Stop, dan tes servo |
| `status_alat` | Heartbeat dan status conveyor |

## Catatan kalibrasi dan batasan

- `T_SORTIR = 5000` menentukan durasi conveyor aktif.
- `SERVO_PUSH = 70` menentukan sudut dorong servo.
- Nilai `C` di bawah 600 atau warna yang tidak terklasifikasi sebagai merah/biru diperlakukan sebagai `kosong`.
- Klasifikasi warna perlu diuji dengan benda dan pencahayaan aktual. Kode hanya mengenali merah dan biru; hasil selain merah/biru diperlakukan sebagai `kosong` untuk memungkinkan sistem kembali ke standby.
- Letakkan satu benda tepat di bawah sensor dan tunggu siklus selesai sebelum meletakkan benda berikutnya.
