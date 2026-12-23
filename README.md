# Alarm Kering Pompa Air — ESP32 + YF-S201 + OLED + Buzzer

Pompa air menyala tetapi air tidak naik? Itu gejala ngempos, kleb
(foot valve) bocor, pipa hisap kemasukan udara, sumber air kering,
atau impeller aus. Kalau dibiarkan menyala kering, seal mekanis
pompa bisa kepanasan dan rusak, listrik pun terbuang percuma.

Alat ini memantau aliran air di pipa keluar pompa memakai sensor
aliran YF-S201. Geser saklar status saat pompa dinyalakan; alat
memberi waktu tunggu pancingan 20 detik supaya air sempat naik.
Sesudah itu, bila aliran di bawah 1,0 liter per menit terus-menerus
selama 30 detik, buzzer berbunyi berpola dan LED merah berkedip:
pompa nyala kering, matikan dan cek sekarang. Layar OLED menampilkan
angka aliran besar-besar beserta statusnya, dan ada tombol untuk
mendiamkan bunyi selama 10 menit (LED tetap berkedip). Alarm selesai
sendiri bila aliran kembali normal atau saklar status dimatikan.

Alat ini hanya memantau aliran. Ia tidak menyentuh listrik PLN,
tidak menyalakan atau mematikan pompa, dan tidak memperbaiki
penyebab air tidak naik.

Video YouTube (Short): https://youtube.com/shorts/_OCCAz3qhh4
Video YouTube (tutorial lengkap): https://www.youtube.com/watch?v=8b1QyIXwnOM
Channel: Sagalana — https://www.youtube.com/@sagalana8347

## Skema

![Skema alarm kering pompa air](schematic.png)

## Tabel wiring

| Komponen | Pin komponen | Pin ESP32 / tujuan |
|---|---|---|
| YF-S201 | VCC | 5V (VIN) |
| YF-S201 | GND | GND |
| YF-S201 | Sinyal | resistor 10k ke simpul tengah, simpul tengah ke GPIO14, resistor 20k dari simpul tengah ke GND |
| OLED SSD1306 (I2C 0x3C) | VCC | 3V3 |
| OLED SSD1306 | GND | GND |
| OLED SSD1306 | SDA | GPIO21 |
| OLED SSD1306 | SCL | GPIO22 |
| Buzzer aktif | + | 5V (VIN) |
| Buzzer aktif | - | kolektor transistor 2N2222 |
| 2N2222 | Emitor | GND |
| 2N2222 | Basis | GPIO27 lewat resistor 1k ohm |
| LED merah | Anoda | GPIO25 lewat resistor 220 ohm |
| LED merah | Katoda | GND |
| Saklar status pompa | Kaki 1 | GPIO33 |
| Saklar status pompa | Kaki 2 | GND (pull-up internal) |
| Tombol diam | Kaki 1 | GPIO32 |
| Tombol diam | Kaki 2 | GND (pull-up internal) |

Pembagi tegangan 10k/20k menurunkan sinyal YF-S201 yang 5V menjadi
sekitar 3,3V di simpul tengah, aman untuk pin GPIO14 ESP32.

## Cara kerja

1. Sensor YF-S201 dipasang di pipa keluar pompa. Angka datasheet
   umumnya: frekuensi pulsa F = 7,5 x Q, dengan Q dalam liter per
   menit (sekitar 450 pulsa per liter). Nilai nyata bisa bergeser,
   jadi kalibrasi dengan gelas ukur dan sesuaikan konstanta
   `PULSA_PER_LITER_MENIT` di sketch bila perlu.
2. ESP32 menghitung pulsa dalam jendela ukur 1 detik; aliran =
   pulsa per detik dibagi 7,5 liter per menit.
3. Saklar status digeser ON saat pompa dinyalakan. Selama 20 detik
   pertama alat menunggu air naik (masa pancingan), belum alarm.
4. Bila sesudah itu aliran di bawah ambang 1,0 liter per menit
   terus selama 30 detik, alarm berbunyi: buzzer 2 beep per
   2 detik, LED merah berkedip tiap 500 ms, OLED menampilkan
   aliran dan status "KERING! MATIKAN".
5. Tombol diam membisukan buzzer 10 menit; LED tetap berkedip.
   Alarm selesai bila aliran kembali di atas ambang atau saklar
   status dimatikan.

## Konfigurasi

Semua pengaturan ada di bagian atas sketch
`AlarmKeringPompaAir/AlarmKeringPompaAir.ino` sebagai konstanta
bernama: pin (`PIN_SINYAL_ALIRAN`, `PIN_BUZZER`, dan seterusnya),
`PULSA_PER_LITER_MENIT` (7,5), `AMBANG_ALIRAN_LPM` (1,0),
`TUNGGU_PANCINGAN_MS` (20000), `KERING_ALARM_MS` (30000), dan
`DIAM_MS` (600000). Ubah di satu tempat itu saja.

## Library

Zip library ada di folder `libraries/`: Adafruit SSD1306,
Adafruit GFX Library, dan Adafruit BusIO. Pasang lewat Arduino IDE
(Sketch, Include Library, Add .ZIP Library) atau ekstrak ke folder
libraries Arduino.

## Verifikasi compile

Tercompile dengan arduino-cli 1.6.0, board ESP32 Dev Module,
ESP32 core 4.0.0: sketch 310.913 byte (23% ruang program),
variabel global 25.056 byte (7% RAM).

Catatan jujur: desain dan kode ini terverifikasi compile, belum
dites fisik sebagai satu alat jadi. Angka aliran contoh di video
(15 liter per menit) adalah ilustrasi, bukan hasil ukur.

## Keselamatan

Pompa yang menyala kering harus segera dimatikan. Perbaikan
penyebabnya (pancing ulang, ganti kleb, perbaiki pipa hisap)
dikerjakan terpisah dengan pompa dalam keadaan mati. Alat ini tidak
berhubungan dengan instalasi PLN.

## Lisensi

MIT — lihat file LICENSE.
