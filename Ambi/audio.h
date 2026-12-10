// audio.h - the Waveshare ESP32-S3-RGB-Matrix's two microphones: analogue capsules into an ES7210
// ADC, set up over I2C (shared with the IMU and clock), sending 16-bit stereo over I2S.
// Pins (from the board's schematic): MCLK 12, BCLK 43, WS 38, data in 39; ES7210 at 0x40-0x43.
// A task on the other core reads the samples and analyses them (audio_analysis.h); the effects
// get the latest AudioFrame. If no ES7210 answers, audio::ok stays false and the sound effects say so.
// The microphone is off unless turned on in the page (begin / end); the sound never leaves the board.
#pragma once
#include <Wire.h>
#include <driver/i2s_std.h>
#include "audio_analysis.h"

namespace audio {

static const int PIN_MCLK = 12, PIN_BCLK = 43, PIN_WS = 38, PIN_DIN = 39;
static const int RATE = 48000;  // MCLK 12.288 MHz (256 x)
static i2s_chan_handle_t rx = nullptr;
static bool ok = false;
static uint8_t addr = 0;
#ifdef ARDUINO_ADAFRUIT_MATRIXPORTAL_ESP32S3
static const bool hasCodec = false;
#else
static const bool hasCodec = true;
#endif
static bool useMeter = !hasCodec, meterEnabled = false;
static uint32_t meterDue = 0;
static int decibels = -1;
static fx::AudioAnalyser analyser;
static fx::AudioFrame shared;
static portMUX_TYPE mux = portMUX_INITIALIZER_UNLOCKED;
static volatile uint32_t lastSeq = 0;
static volatile bool running = false, taskDone = true;
static bool analyserReady = false;

static bool wr(uint8_t r, uint8_t v) {
  Wire.beginTransmission(addr); Wire.write(r); Wire.write(v);
  return Wire.endTransmission() == 0;
}
static bool rd(uint8_t r, uint8_t& v) {
  Wire.beginTransmission(addr); Wire.write(r);
  if (Wire.endTransmission(false) != 0) return false;
  if (Wire.requestFrom((int)addr, 1) != 1) return false;
  v = Wire.read();
  return true;
}
static bool upd(uint8_t r, uint8_t mask, uint8_t v) {
  uint8_t x;
  if (!rd(r, x)) return false;
  return wr(r, (x & ~mask) | (v & mask));
}

// ES7210 power-up for MCLK 12.288 MHz / 48 kHz, slave, 16-bit I2S, two mics per data pin
// (the sequence used by Espressif's and ESPHome's ES7210 drivers)
static bool codecInit(float gainDb) {
  bool k = true;
  k &= wr(0x00, 0xFF); k &= wr(0x00, 0x32);   // reset
  k &= wr(0x01, 0x3F);                        // clocks off while configuring
  k &= wr(0x09, 0x30); k &= wr(0x0A, 0x30);   // power-up timing
  k &= wr(0x23, 0x2A); k &= wr(0x22, 0x0A);   // high-pass filters
  k &= wr(0x20, 0x0A); k &= wr(0x21, 0x2A);
  k &= upd(0x08, 0x01, 0x00);                 // slave: the ESP32 makes the clocks
  k &= wr(0x40, 0xC3);                        // analogue power
  k &= wr(0x41, 0x70); k &= wr(0x42, 0x70);   // mic bias
  k &= wr(0x11, 0x60); k &= wr(0x12, 0x00);   // 16-bit I2S, not TDM
  // clock dividers for 12.288 MHz -> 48 kHz: adc_div 1, doubler, DLL, OSR 0x20, LRCK / 256
  k &= wr(0x02, 0x01 | (1 << 6) | (1 << 7));
  k &= wr(0x07, 0x20); k &= wr(0x04, 0x01); k &= wr(0x05, 0x00);
  // microphone gain (0 - 37.5 dB)
  gainDb += 0.5f;
  uint8_t gv = gainDb <= 33.f ? (uint8_t)(gainDb / 3.f) : (gainDb < 36.f ? 12 : (gainDb < 37.f ? 13 : 14));
  for (int i = 0; i < 4; i++) k &= upd(0x43 + i, 0x10, 0x00);
  k &= wr(0x4B, 0xFF); k &= wr(0x4C, 0xFF);
  k &= upd(0x01, 0x0B, 0x00);
  k &= wr(0x4B, 0x00); k &= wr(0x4C, 0x00);
  for (int i = 0; i < 4; i++) { k &= upd(0x43 + i, 0x10, 0x10); k &= upd(0x43 + i, 0x0F, gv); }
  for (int i = 0; i < 4; i++) k &= wr(0x47 + i, 0x08);  // mic channels on
  k &= wr(0x06, 0x04);                        // DLL off once locked
  k &= wr(0x4B, 0x0F); k &= wr(0x4C, 0x0F);   // bias, ADC, PGA on
  k &= wr(0x00, 0x71); k &= wr(0x00, 0x41);   // run
  return k;
}

static void task(void*) {
  int16_t* buf = (int16_t*)malloc(fx::AudioAnalyser::HOP * 2 * sizeof(int16_t));
  fx::AudioFrame* f = new fx::AudioFrame();
  if (!buf || !f) { free(buf); delete f; taskDone = true; vTaskDelete(nullptr); }
  while (running) {
    size_t got = 0;
    if (i2s_channel_read(rx, buf, fx::AudioAnalyser::HOP * 2 * sizeof(int16_t), &got, 200) != ESP_OK || !got) continue;
    if (analyser.feed(buf, got / (2 * sizeof(int16_t)), *f)) {
      f->ok = true;
      portENTER_CRITICAL(&mux);
      shared = *f;
      portEXIT_CRITICAL(&mux);
      lastSeq = f->seq;
    }
  }
  free(buf);
  delete f;
  taskDone = true;
  vTaskDelete(nullptr);
}

// call after the I2C bus is up (imu::begin)
static void begin(int core) {
  if (useMeter) {
    if (!meterEnabled) {
      meterEnabled = true;
      meterDue = millis();
      addr = 0x48;
    }
    return;
  }
  if (!hasCodec) return;
  if (rx) return;  // already listening
  addr = 0;
  i2s_chan_config_t cc = I2S_CHANNEL_DEFAULT_CONFIG(I2S_NUM_AUTO, I2S_ROLE_MASTER);
  cc.dma_desc_num = 4;
  cc.dma_frame_num = 256;
  if (i2s_new_channel(&cc, nullptr, &rx) != ESP_OK) { Serial.println("Audio: no I2S channel"); return; }
  i2s_std_config_t sc = {};
  sc.clk_cfg = I2S_STD_CLK_DEFAULT_CONFIG(RATE);
  sc.clk_cfg.mclk_multiple = I2S_MCLK_MULTIPLE_256;
  sc.slot_cfg = I2S_STD_PHILIPS_SLOT_DEFAULT_CONFIG(I2S_DATA_BIT_WIDTH_16BIT, I2S_SLOT_MODE_STEREO);
  sc.gpio_cfg.mclk = (gpio_num_t)PIN_MCLK;
  sc.gpio_cfg.bclk = (gpio_num_t)PIN_BCLK;
  sc.gpio_cfg.ws = (gpio_num_t)PIN_WS;
  sc.gpio_cfg.dout = I2S_GPIO_UNUSED;
  sc.gpio_cfg.din = (gpio_num_t)PIN_DIN;
  if (i2s_channel_init_std_mode(rx, &sc) != ESP_OK || i2s_channel_enable(rx) != ESP_OK) {
    Serial.println("Audio: I2S setup failed");
    i2s_del_channel(rx); rx = nullptr;
    return;
  }
  delay(30);  // the ES7210 needs its clocks running before it's set up
  for (uint8_t a = 0x40; a <= 0x43 && !addr; a++) { Wire.beginTransmission(a); if (Wire.endTransmission() == 0) addr = a; }
  if (!addr || !codecInit(30.f)) {
    Serial.println("Audio: no ES7210 microphone ADC found");
    i2s_channel_disable(rx); i2s_del_channel(rx); rx = nullptr;
    return;
  }
  if (!analyserReady) analyserReady = analyser.init(RATE);
  if (!analyserReady) { Serial.println("Audio: out of memory"); i2s_channel_disable(rx); i2s_del_channel(rx); rx = nullptr; return; }
  running = true; taskDone = false;
  if (xTaskCreatePinnedToCore(task, "audio", 4096, nullptr, 1, nullptr, core) != pdPASS) {
    running = false; taskDone = true;
    i2s_channel_disable(rx); i2s_del_channel(rx); rx = nullptr;
    return;
  }
  ok = true;
  Serial.printf("Audio: ES7210 at 0x%02X, %d Hz\n", addr, RATE);
}

// stop listening: the task finishes its read (at most 200 ms), then the ADC powers down
static void end() {
  ok = false;
  meterEnabled = false;
  decibels = -1;
  if (!rx) return;
  running = false;
  for (int i = 0; i < 50 && !taskDone; i++) delay(10);
  if (!taskDone) { running = true; ok = true; return; }  // still busy: leave it running rather than pull the channel away
  i2s_channel_disable(rx); i2s_del_channel(rx); rx = nullptr;
  if (addr) { wr(0x4B, 0xFF); wr(0x4C, 0xFF); wr(0x01, 0x7F); wr(0x06, 0x07); }  // PGA, ADC, bias and clocks off
  Serial.println("Audio: microphone off");
}

// the latest analysis (f.ok false when there's no microphone)
static void latest(fx::AudioFrame& f) {
  if (meterEnabled) {
    uint32_t now = millis();
    if ((int32_t)(now - meterDue) >= 0) {
      meterDue = now + 125;
      if (!ok) {
        uint8_t version;
        ok = rd(0x00, version) && (version == 0x31 || version == 0x32 || version == 0x81)
             && wr(0x07, 0) && wr(0x08, 125);  // fast averaging, high byte first
        if (ok) f = fx::AudioFrame{};
      }
      uint8_t sample;
      ok = ok && rd(0x0a, sample);
      if (ok) {
        decibels = sample;
        f.level = f.levelL = f.levelR = fminf(1.f, fmaxf(0.f, (sample - 35.f) / 55.f));
        ++f.seq;
      } else {
        decibels = -1;
        meterDue = now + 5000;
      }
    }
    f.ok = ok;
    return;
  }
  if (!ok) { f.ok = false; return; }
  portENTER_CRITICAL(&mux);
  f = shared;
  portEXIT_CRITICAL(&mux);
}

}  // namespace audio
