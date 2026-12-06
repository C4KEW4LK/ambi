// rtc.h - PCF85063 real-time clock on the Waveshare ESP32-S3-RGB-Matrix (I2C 0x51, same bus as
// the IMU). Keeps the time while WiFi is off and through restarts (and power cuts if the board's
// backup battery is fitted). Stores UTC; the clock overlay applies the time zone.
#pragma once
#include <Arduino.h>
#include <Wire.h>
#include <time.h>
#include <sys/time.h>

namespace rtc {

static const uint8_t ADDR = 0x51;
static bool ok = false;

static uint8_t bcd2(uint8_t v) { return (v >> 4) * 10 + (v & 0x0F); }
static uint8_t tobcd(int v) { return (uint8_t)(((v / 10) << 4) | (v % 10)); }

// call after Wire.begin (imu::begin does that)
static bool begin() {
  Wire.beginTransmission(ADDR);
  ok = Wire.endTransmission() == 0;
  Serial.printf("PCF85063 RTC: %s\n", ok ? "found" : "not found");
  return ok;
}

// Set the system clock from the RTC. Returns false if the RTC lost its time (oscillator stop flag).
static bool load() {
  if (!ok) return false;
  Wire.beginTransmission(ADDR);
  Wire.write(0x04);
  if (Wire.endTransmission(false) != 0 || Wire.requestFrom((int)ADDR, 7) != 7) return false;
  uint8_t r[7];
  for (int i = 0; i < 7; i++) r[i] = Wire.read();
  if (r[0] & 0x80) { Serial.println("RTC time not set (oscillator stopped)"); return false; }
  struct tm t = {};
  t.tm_sec = bcd2(r[0] & 0x7F);
  t.tm_min = bcd2(r[1] & 0x7F);
  t.tm_hour = bcd2(r[2] & 0x3F);
  t.tm_mday = bcd2(r[3] & 0x3F);
  t.tm_mon = bcd2(r[5] & 0x1F) - 1;
  t.tm_year = bcd2(r[6]) + 100;  // 2000-2099
  // the RTC holds UTC: convert without the local time zone
  char* oldTz = getenv("TZ");
  String saved = oldTz ? String(oldTz) : String("");
  setenv("TZ", "UTC0", 1); tzset();
  time_t e = mktime(&t);
  if (saved.length()) setenv("TZ", saved.c_str(), 1); else unsetenv("TZ");
  tzset();
  if (e < 1700000000) return false;
  struct timeval tv = {e, 0};
  settimeofday(&tv, nullptr);
  Serial.printf("Time from RTC: %ld\n", (long)e);
  return true;
}

// Write the current system time (UTC) to the RTC
static void save() {
  if (!ok) return;
  time_t now = time(nullptr);
  if (now < 1700000000) return;
  struct tm t;
  gmtime_r(&now, &t);
  Wire.beginTransmission(ADDR);
  Wire.write(0x04);
  Wire.write(tobcd(t.tm_sec));          // also clears the oscillator stop flag
  Wire.write(tobcd(t.tm_min));
  Wire.write(tobcd(t.tm_hour));
  Wire.write(tobcd(t.tm_mday));
  Wire.write(tobcd(t.tm_wday));
  Wire.write(tobcd(t.tm_mon + 1));
  Wire.write(tobcd(t.tm_year - 100));
  Wire.endTransmission();
}

}  // namespace rtc
