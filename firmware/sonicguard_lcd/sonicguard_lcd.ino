/*
  SonicGuard live classifier with 16x2 parallel LCD (4-bit mode)
  - INMP441 on ESP32: BCLK=14, WS=13, SD=32, L/R pin to GND
  - LCD: RS=19, EN=23, D4=18, D5=25, D6=26, D7=27
  - Serial Monitor at 115200 baud still prints every window.

  NOTE: this sketch needs YOUR Edge Impulse Arduino library.
  Export it from your Edge Impulse project (Deployment > Arduino library),
  install the .zip, and change the include below to your library's name.
*/

#define EIDSP_QUANTIZE_FILTERBANK 0

#include <SonicGuard_inferencing.h>
#include "driver/i2s.h"
#include <LiquidCrystal.h>

// ---------- Pins ----------
#define I2S_BCLK   14
#define I2S_WS     13
#define I2S_SD     32
#define I2S_PORT   I2S_NUM_0

#define LCD_RS     19
#define LCD_EN     23
#define LCD_D4     18
#define LCD_D5     25
#define LCD_D6     26
#define LCD_D7     27

// L/R pin on GND = LEFT channel. If every window prints peak 0,
// change this to I2S_CHANNEL_FMT_ONLY_RIGHT.
#define MIC_CHANNEL I2S_CHANNEL_FMT_ONLY_LEFT

// ---------- Decision settings ----------
#define MIN_CONF       0.80f   // a fault must reach this confidence to count
#define CONFIRM_COUNT  3       // same result this many windows in a row to change status

// Defined here, before any function, so Arduino's auto-generated prototypes can see it
enum Status { ST_NORMAL = 0, ST_WARNING = 1, ST_CRITICAL = 2 };

// ---------- LCD ----------
static LiquidCrystal lcd(LCD_RS, LCD_EN, LCD_D4, LCD_D5, LCD_D6, LCD_D7);
static char last1[17] = "";
static char last2[17] = "";

// Only redraws when the text changes, so the screen does not flicker
static void showLcd(const char *l1, const char *l2) {
  char b1[17], b2[17];
  snprintf(b1, sizeof(b1), "%-16s", l1);
  snprintf(b2, sizeof(b2), "%-16s", l2);
  if (strcmp(b1, last1) != 0) {
    lcd.setCursor(0, 0);
    lcd.print(b1);
    strcpy(last1, b1);
  }
  if (strcmp(b2, last2) != 0) {
    lcd.setCursor(0, 1);
    lcd.print(b2);
    strcpy(last2, b2);
  }
}

static const char *causeText(const char *label) {
  if (strcmp(label, "blocked") == 0)     return "Blocked airflow";
  if (strcmp(label, "loose_blade") == 0) return "Loose blade";
  if (strcmp(label, "normal") == 0)      return "Fan running OK";
  if (strcmp(label, "silence") == 0)     return "Quiet / fan off";
  if (strcmp(label, "noise") == 0)       return "Noise ignored";
  return "Unknown";
}

// ---------- Sample conversion (same as recorder) ----------
static float dcLevel = 0.0f;

static inline int16_t convertSample(int32_t s) {
  float x = (float)(s >> 16);              // INMP441: 24-bit data in a 32-bit word
  dcLevel += (x - dcLevel) * 0.0005f;      // remove the slow DC offset
  float v = x - dcLevel;
  if (v > 32767.0f)  v = 32767.0f;
  if (v < -32768.0f) v = -32768.0f;
  return (int16_t)v;
}

// ---------- Audio buffer ----------
static int16_t audio[EI_CLASSIFIER_RAW_SAMPLE_COUNT];

static void i2sInit() {
  i2s_config_t cfg = {};
  cfg.mode = (i2s_mode_t)(I2S_MODE_MASTER | I2S_MODE_RX);
  cfg.sample_rate = EI_CLASSIFIER_FREQUENCY;
  cfg.bits_per_sample = I2S_BITS_PER_SAMPLE_32BIT;
  cfg.channel_format = MIC_CHANNEL;
  cfg.communication_format = I2S_COMM_FORMAT_STAND_I2S;
  cfg.intr_alloc_flags = ESP_INTR_FLAG_LEVEL1;
  cfg.dma_buf_count = 8;
  cfg.dma_buf_len = 256;
  cfg.use_apll = false;

  i2s_pin_config_t pins = {};
  pins.mck_io_num = I2S_PIN_NO_CHANGE;
  pins.bck_io_num = I2S_BCLK;
  pins.ws_io_num = I2S_WS;
  pins.data_out_num = I2S_PIN_NO_CHANGE;
  pins.data_in_num = I2S_SD;

  i2s_driver_install(I2S_PORT, &cfg, 0, NULL);
  i2s_set_pin(I2S_PORT, &pins);
  i2s_zero_dma_buffer(I2S_PORT);
}

// Fill one full window (1 second) of audio
static void recordWindow(int &peak) {
  static int32_t raw[256];
  size_t n = 0;
  peak = 0;
  while (n < EI_CLASSIFIER_RAW_SAMPLE_COUNT) {
    size_t bytes = 0;
    i2s_read(I2S_PORT, raw, sizeof(raw), &bytes, portMAX_DELAY);
    int cnt = bytes / 4;
    for (int i = 0; i < cnt && n < EI_CLASSIFIER_RAW_SAMPLE_COUNT; i++) {
      int16_t v = convertSample(raw[i]);
      audio[n++] = v;
      int a = abs((int)v);
      if (a > peak) peak = a;
    }
  }
}

static int getAudioData(size_t offset, size_t length, float *out_ptr) {
  numpy::int16_to_float(&audio[offset], out_ptr, length);
  return 0;
}

// ---------- Status logic ----------
static const char *statusName[] = { "NORMAL", "WARNING", "CRITICAL" };

static Status confirmed = ST_NORMAL;
static Status candidate = ST_NORMAL;
static int candidateCount = 0;
static const char *lastNormLabel = "silence";   // what the screen shows while NORMAL
static const char *lastCritLabel = "blocked";   // what the screen shows while CRITICAL

static Status decide(const char *label, float conf) {
  if (conf < MIN_CONF) return ST_WARNING;                       // not sure what it is
  if (strcmp(label, "normal") == 0)  return ST_NORMAL;
  if (strcmp(label, "silence") == 0) return ST_NORMAL;
  if (strcmp(label, "noise") == 0)   return ST_NORMAL;          // music, talking, claps (harmless)
  return ST_CRITICAL;                                           // loose_blade or blocked
}

void setup() {
  Serial.begin(115200);
  delay(500);
  Serial.println("\nSonicGuard live classifier + LCD");
  Serial.printf("Sample rate %d Hz, window %d samples, classes %d\n",
                (int)EI_CLASSIFIER_FREQUENCY,
                (int)EI_CLASSIFIER_RAW_SAMPLE_COUNT,
                (int)EI_CLASSIFIER_LABEL_COUNT);

  lcd.begin(16, 2);
  lcd.clear();
  showLcd("SonicGuard", "Starting...");

  i2sInit();
  Serial.println("Listening...\n");
}

void loop() {
  int peak = 0;
  recordWindow(peak);

  signal_t signal;
  signal.total_length = EI_CLASSIFIER_RAW_SAMPLE_COUNT;
  signal.get_data = &getAudioData;
  ei_impulse_result_t result = { 0 };

  EI_IMPULSE_ERROR err = run_classifier(&signal, &result, false);
  if (err != EI_IMPULSE_OK) {
    Serial.printf("ERR: classifier failed (%d)\n", err);
    return;
  }

  // Find the top class
  int best = 0;
  for (size_t i = 1; i < EI_CLASSIFIER_LABEL_COUNT; i++) {
    if (result.classification[i].value > result.classification[best].value) best = i;
  }
  const char *label = result.classification[best].label;
  float conf = result.classification[best].value;

  // Require the same result several windows in a row before changing status
  Status now = decide(label, conf);
  if (now == ST_NORMAL)   lastNormLabel = label;
  if (now == ST_CRITICAL) lastCritLabel = label;

  if (now == candidate) {
    candidateCount++;
  } else {
    candidate = now;
    candidateCount = 1;
  }
  if (candidateCount >= CONFIRM_COUNT) confirmed = candidate;

  // LCD
  if (confirmed == ST_NORMAL) {
    showLcd("Status: NORMAL", causeText(lastNormLabel));
  } else if (confirmed == ST_WARNING) {
    showLcd("Status: WARNING", "Unsure sound");
  } else {
    showLcd("!! CRITICAL !!", causeText(lastCritLabel));
  }

  // Serial
  Serial.printf("peak %5d | ", peak);
  for (size_t i = 0; i < EI_CLASSIFIER_LABEL_COUNT; i++) {
    Serial.printf("%s %.2f  ", result.classification[i].label, result.classification[i].value);
  }
  Serial.printf("| top: %s (%.2f) | STATUS: %s\n", label, conf, statusName[confirmed]);
}

#if !defined(EI_CLASSIFIER_SENSOR) || EI_CLASSIFIER_SENSOR != EI_CLASSIFIER_SENSOR_MICROPHONE
#error "Invalid model for current sensor."
#endif
