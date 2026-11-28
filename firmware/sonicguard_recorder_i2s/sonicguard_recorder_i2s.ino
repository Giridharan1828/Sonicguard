/*
  SonicGuard RECORDER for the INMP441 (I2S) microphone
  ----------------------------------------------------
  Same job as the analog recorder: wait for 'g' from the laptop, then stream
  RECORD_SECONDS of 16 kHz, 16-bit mono audio over USB serial.
  Use save_audio.py on the laptop (unchanged) to save .wav files.

  INMP441 wiring:
    VDD -> 3.3V      GND -> GND      L/R -> GND (left channel)
    SCK -> GPIO 14   WS  -> GPIO 13  SD  -> GPIO 32
  (These pins avoid your LCD, LEDs and buzzer.)

  Board: "ESP32 Dev Module". ESP32 Arduino core 2.0.7+ or 3.x.
  If the compiler shows an I2S "deprecated" warning, ignore it.
*/

#include <Arduino.h>
#include <driver/i2s.h>

#define I2S_PORT        I2S_NUM_0
#define I2S_BCLK        14
#define I2S_WS          13
#define I2S_SD          32

#define SAMPLE_RATE     16000
#define RECORD_SECONDS  10        // must match --seconds in save_audio.py
#define BAUD            921600

static float dcLevel = 0.0f;

static inline int16_t convertSample(int32_t s) {
  float x = (float)(s >> 16);                 // INMP441: 24-bit data in a 32-bit word
  dcLevel += (x - dcLevel) * 0.0005f;         // remove the slow DC offset
  float v = x - dcLevel;
  if (v > 32767.0f)  v = 32767.0f;
  if (v < -32768.0f) v = -32768.0f;
  return (int16_t)v;
}

void i2sInit(int rate) {
  i2s_config_t cfg = {};
  cfg.mode = (i2s_mode_t)(I2S_MODE_MASTER | I2S_MODE_RX);
  cfg.sample_rate = rate;
  cfg.bits_per_sample = I2S_BITS_PER_SAMPLE_32BIT;
  cfg.channel_format = I2S_CHANNEL_FMT_ONLY_LEFT;   // L/R pin tied to GND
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
}

void recordClip() {
  static int32_t raw[256];
  static int16_t out[256];
  const uint32_t total = (uint32_t)SAMPLE_RATE * RECORD_SECONDS;
  uint32_t done = 0;
  size_t skip = 0;
  // Throw away audio that piled up while idle, so the clip starts clean
  for (int i = 0; i < 10; i++) {
    i2s_read(I2S_PORT, raw, sizeof(raw), &skip, portMAX_DELAY);
    for (size_t k = 0; k < skip / 4; k++) convertSample(raw[k]);
  }

  while (done < total) {
    uint32_t want = total - done;
    if (want > 256) want = 256;
    size_t got = 0;
    i2s_read(I2S_PORT, raw, want * 4, &got, portMAX_DELAY);
    uint32_t cnt = got / 4;
    for (uint32_t i = 0; i < cnt; i++) out[i] = convertSample(raw[i]);
    Serial.write((uint8_t *)out, cnt * 2);
    done += cnt;
  }
}

void setup() {
  Serial.setTxBufferSize(32768);
  Serial.begin(BAUD);
  i2sInit(SAMPLE_RATE);

  // Let the microphone start up and settle, throw away the first samples
  static int32_t tmp[256];
  size_t got;
  // Warm-up (~0.75 s): the mic settles and the DC tracker locks on
  for (int i = 0; i < 48; i++) {
    i2s_read(I2S_PORT, tmp, sizeof(tmp), &got, portMAX_DELAY);
    for (size_t k = 0; k < got / 4; k++) convertSample(tmp[k]);
  }
}

void loop() {
  if (Serial.available()) {
    char c = Serial.read();
    if (c == 'g') {
      recordClip();
    }
  }
}
