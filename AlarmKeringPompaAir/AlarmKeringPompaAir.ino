/*
 * Alarm Kering Pompa Air — ESP32 + sensor aliran YF-S201 + OLED + buzzer
 *
 * Pompa menyala tetapi air tidak naik (ngempos, kleb/foot valve bocor,
 * pipa hisap kemasukan udara, sumber kering, impeller aus) membuat
 * seal mekanis pompa kepanasan dan boros listrik. Alat ini MEMANTAU
 * aliran di pipa keluar pompa: saklar status digeser saat pompa
 * dinyalakan, lalu bila aliran di bawah ambang terus-menerus sesudah
 * masa tunggu pancingan, buzzer berbunyi berpola dan LED merah
 * berkedip supaya pompa segera dimatikan dan dicek.
 *
 * Alat ini hanya memantau. Ia tidak menyentuh PLN, tidak menyalakan
 * atau mematikan pompa, dan tidak memperbaiki penyebab air tidak naik.
 *
 * Video YouTube (Short): https://youtube.com/shorts/_OCCAz3qhh4
 * Video YouTube (tutorial lengkap): https://www.youtube.com/watch?v=8b1QyIXwnOM
 * Channel: Sagalana — https://www.youtube.com/@sagalana8347
 *
 * Wiring:
 *   YF-S201  VCC -> 5V, GND -> GND,
 *            sinyal -> resistor 10k -> simpul tengah -> GPIO14,
 *            simpul tengah -> resistor 20k -> GND
 *            (pembagi tegangan: sinyal 5V diturunkan ke sekitar 3,3V)
 *   OLED SSD1306 I2C 0x3C: VCC 3V3, GND, SDA GPIO21, SCL GPIO22
 *   Buzzer aktif: + ke 5V, - ke kolektor 2N2222, emitor ke GND,
 *                 basis GPIO27 lewat resistor 1k
 *   LED merah: GPIO25 lewat resistor 220 ohm, katoda ke GND
 *   Saklar status "pompa dinyalakan": GPIO33 ke GND (pull-up internal)
 *   Tombol diam: GPIO32 ke GND (pull-up internal)
 *
 * Library: Adafruit SSD1306 + Adafruit GFX + Adafruit BusIO
 * (zip tersedia di folder libraries/ repo ini).
 */

#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>

// ---------------- Konfigurasi pin ----------------
constexpr uint8_t PIN_SINYAL_ALIRAN = 14;  // pulsa YF-S201 (interrupt)
constexpr uint8_t PIN_SDA_OLED      = 21;
constexpr uint8_t PIN_SCL_OLED      = 22;
constexpr uint8_t PIN_BUZZER        = 27;  // basis 2N2222 lewat 1k
constexpr uint8_t PIN_LED_MERAH     = 25;  // lewat resistor 220 ohm
constexpr uint8_t PIN_SAKLAR_STATUS = 33;  // ON = pompa dinyalakan
constexpr uint8_t PIN_TOMBOL_DIAM   = 32;

// ---------------- Konfigurasi perilaku ----------------
// Angka datasheet umum YF-S201: frekuensi pulsa F = 7,5 x Q,
// Q dalam liter/menit (sekitar 450 pulsa per liter).
// Nilai nyata tiap sensor bisa bergeser; kalibrasi dengan gelas ukur
// dan ubah konstanta ini bila perlu.
constexpr float    PULSA_PER_LITER_MENIT = 7.5f;
constexpr float    AMBANG_ALIRAN_LPM     = 1.0f;    // di bawah ini = kering
constexpr uint32_t JENDELA_UKUR_MS       = 1000;    // ukur tiap 1 detik
constexpr uint32_t TUNGGU_PANCINGAN_MS   = 20000;   // beri waktu air naik
constexpr uint32_t KERING_ALARM_MS       = 30000;   // kering terus -> alarm
constexpr uint32_t DIAM_MS               = 600000;  // tombol diam 10 menit
constexpr uint32_t KEDIP_LED_MS          = 500;
constexpr uint32_t POLA_BUZZER_MS        = 2000;    // 2 beep per 2 detik
constexpr uint32_t BEEP_MS               = 180;
constexpr uint32_t DEBOUNCE_MS           = 40;
constexpr uint8_t  ALAMAT_OLED           = 0x3C;
constexpr int      LEBAR_OLED            = 128;
constexpr int      TINGGI_OLED           = 64;

Adafruit_SSD1306 oled(LEBAR_OLED, TINGGI_OLED, &Wire, -1);

volatile uint32_t jumlahPulsa = 0;

void IRAM_ATTR hitungPulsa() {
  jumlahPulsa++;
}

enum class Keadaan { MATI, TUNGGU_PANCINGAN, NORMAL, KERING, ALARM };

Keadaan  keadaan          = Keadaan::MATI;
float    aliranLpm        = 0.0f;
uint32_t waktuSaklarOn    = 0;
uint32_t waktuKeringMulai = 0;
uint32_t diamSampai       = 0;
uint32_t ukurTerakhir     = 0;
bool     saklarSebelumnya = false;
bool     tombolSebelumnya = false;
uint32_t tombolBerubah    = 0;

bool bacaSaklarStatus() {
  return digitalRead(PIN_SAKLAR_STATUS) == LOW;  // aktif ke GND
}

bool tombolDiamDitekan(uint32_t sekarang) {
  bool terbaca = digitalRead(PIN_TOMBOL_DIAM) == LOW;
  if (terbaca != tombolSebelumnya && sekarang - tombolBerubah > DEBOUNCE_MS) {
    tombolBerubah = sekarang;
    tombolSebelumnya = terbaca;
    return terbaca;  // true hanya pada tepi tekan
  }
  return false;
}

void perbaruiAliran(uint32_t sekarang) {
  if (sekarang - ukurTerakhir < JENDELA_UKUR_MS) return;
  ukurTerakhir = sekarang;
  noInterrupts();
  uint32_t pulsa = jumlahPulsa;
  jumlahPulsa = 0;
  interrupts();
  // pulsa per detik dibagi 7,5 = liter per menit (datasheet YF-S201)
  aliranLpm = (float)pulsa / PULSA_PER_LITER_MENIT;
}

void perbaruiKeadaan(uint32_t sekarang) {
  bool saklarOn = bacaSaklarStatus();
  if (saklarOn && !saklarSebelumnya) {
    waktuSaklarOn = sekarang;
    keadaan = Keadaan::TUNGGU_PANCINGAN;
  }
  saklarSebelumnya = saklarOn;

  if (!saklarOn) {
    keadaan = Keadaan::MATI;
    return;
  }
  if (sekarang - waktuSaklarOn < TUNGGU_PANCINGAN_MS) {
    keadaan = Keadaan::TUNGGU_PANCINGAN;
    return;
  }
  if (aliranLpm >= AMBANG_ALIRAN_LPM) {
    keadaan = Keadaan::NORMAL;  // aliran kembali: alarm selesai
    return;
  }
  if (keadaan != Keadaan::KERING && keadaan != Keadaan::ALARM) {
    waktuKeringMulai = sekarang;
    keadaan = Keadaan::KERING;
  }
  if (sekarang - waktuKeringMulai >= KERING_ALARM_MS) {
    keadaan = Keadaan::ALARM;
  }
}

void perbaruiKeluaran(uint32_t sekarang) {
  bool alarm = (keadaan == Keadaan::ALARM);
  bool diam  = (int32_t)(diamSampai - sekarang) > 0;

  // LED merah berkedip selama alarm, tetap walau buzzer didiamkan.
  bool ledNyala = alarm && ((sekarang / KEDIP_LED_MS) % 2 == 0);
  digitalWrite(PIN_LED_MERAH, ledNyala ? HIGH : LOW);

  // Buzzer berpola 2 beep pendek per 2 detik.
  bool buzzerNyala = false;
  if (alarm && !diam) {
    uint32_t fase = sekarang % POLA_BUZZER_MS;
    buzzerNyala = (fase < BEEP_MS) ||
                  (fase >= 2 * BEEP_MS && fase < 3 * BEEP_MS);
  }
  digitalWrite(PIN_BUZZER, buzzerNyala ? HIGH : LOW);
}

const char *teksKeadaan() {
  switch (keadaan) {
    case Keadaan::MATI:            return "POMPA MATI";
    case Keadaan::TUNGGU_PANCINGAN:return "TUNGGU AIR NAIK";
    case Keadaan::NORMAL:          return "ALIRAN NORMAL";
    case Keadaan::KERING:          return "ALIRAN KERING...";
    case Keadaan::ALARM:           return "KERING! MATIKAN";
  }
  return "";
}

void gambarOled() {
  oled.clearDisplay();
  oled.setTextColor(SSD1306_WHITE);
  oled.setTextSize(1);
  oled.setCursor(0, 0);
  oled.print("ALIRAN LITER/MENIT");
  oled.setTextSize(4);
  oled.setCursor(0, 16);
  oled.print(aliranLpm, 1);
  oled.setTextSize(1);
  oled.setCursor(0, 54);
  oled.print(teksKeadaan());
  oled.display();
}

void setup() {
  pinMode(PIN_SINYAL_ALIRAN, INPUT);
  pinMode(PIN_BUZZER, OUTPUT);
  pinMode(PIN_LED_MERAH, OUTPUT);
  pinMode(PIN_SAKLAR_STATUS, INPUT_PULLUP);
  pinMode(PIN_TOMBOL_DIAM, INPUT_PULLUP);
  digitalWrite(PIN_BUZZER, LOW);
  digitalWrite(PIN_LED_MERAH, LOW);
  attachInterrupt(digitalPinToInterrupt(PIN_SINYAL_ALIRAN),
                  hitungPulsa, RISING);

  Wire.begin(PIN_SDA_OLED, PIN_SCL_OLED);
  oled.begin(SSD1306_SWITCHCAPVCC, ALAMAT_OLED);
  gambarOled();
}

void loop() {
  uint32_t sekarang = millis();
  if (tombolDiamDitekan(sekarang) && keadaan == Keadaan::ALARM) {
    diamSampai = sekarang + DIAM_MS;
  }
  perbaruiAliran(sekarang);
  perbaruiKeadaan(sekarang);
  perbaruiKeluaran(sekarang);

  static uint32_t gambarTerakhir = 0;
  if (sekarang - gambarTerakhir >= 250) {
    gambarTerakhir = sekarang;
    gambarOled();
  }
}
