// imu.h - minimal QMI8658 accelerometer driver + panel-frame calibration.
// Waveshare ESP32-S3-RGB-Matrix: QMI8658 on I2C SDA=47, SCL=48 (address 0x6B or 0x6A).
//
// Frames
//   sensor frame : raw accelerometer axes (depends on how the chip sits on the board)
//   panel frame  : X = right, Y = down, Z = into the screen, for the panel in its
//                  normal landscape position (rotation 0). Right-handed.
// The calibration is a 3x3 matrix whose rows are the panel axes expressed in the sensor frame.
#pragma once
#include <Arduino.h>
#include <Wire.h>
#include <math.h>

namespace imu {

#ifdef ARDUINO_ADAFRUIT_MATRIXPORTAL_ESP32S3
static const int SDA_PIN = SDA, SCL_PIN = SCL;
#else
static const int SDA_PIN = 47, SCL_PIN = 48;
#endif

struct Cal {
  uint32_t magic = 0;   // CAL_MAGIC when valid
#ifdef ARDUINO_ADAFRUIT_MATRIXPORTAL_ESP32S3
  // uncalibrated: the board in the stand's base, about 90 degrees from the screen (measured with the
  // two-step calibration on the reference build; calibrate again for any other mounting)
  float m[3][3] = {{0.215f, 0.018f, 0.977f}, {-0.039f, 0.999f, -0.010f}, {-0.976f, -0.036f, 0.215f}};
#else
  float m[3][3] = {{1, 0, 0}, {0, 1, 0}, {0, 0, 1}};
#endif
  float a1[3] = {0, 0, 0};  // step 1 sample (landscape upright), kept until step 2
  uint8_t step1 = 0;
};
static const uint32_t CAL_MAGIC = 0x51A8C001;

static uint8_t addr = 0;
static bool ok = false;            // found and set up at boot
static uint32_t lastRead = 0;      // millis() of the last good sample (0: none yet)
#ifdef ARDUINO_ADAFRUIT_MATRIXPORTAL_ESP32S3
static const char* const CHIP = "LIS3DH";
#else
static const char* const CHIP = "QMI8658";
#endif
static float raw[3] = {0, 0, 0};   // latest sample, g, sensor frame
static float lp[3] = {0, 0, 0};    // low-passed (~0.15 s), g, sensor frame
static bool primed = false;
static Cal cal;
static uint8_t offset = 0;         // extra quarter turns (user fix-up from the web page)
// How the QMI8658 sits relative to the panel on the Waveshare ESP32-S3-RGB-Matrix mounted on a
// 128x64 panel: the raw sensor axes are a quarter turn from the panel's. Used when not calibrated.
#ifdef ARDUINO_ADAFRUIT_MATRIXPORTAL_ESP32S3
static const uint8_t DEFAULT_TURNS = 0;  // the default matrix above already gives the panel's axes
#else
static const uint8_t DEFAULT_TURNS = 3;
#endif

static bool wr(uint8_t reg, uint8_t v) {
  Wire.beginTransmission(addr);
  Wire.write(reg);
  Wire.write(v);
  return Wire.endTransmission() == 0;
}
static bool rd(uint8_t reg, uint8_t* buf, int n) {
  Wire.beginTransmission(addr);
  Wire.write(reg);
  if (Wire.endTransmission(false) != 0) return false;
  if (Wire.requestFrom((int)addr, n) != n) return false;
  for (int i = 0; i < n; i++) buf[i] = Wire.read();
  return true;
}

// QMI8658 registers
enum : uint8_t { WHO_AM_I = 0x00, CTRL1 = 0x02, CTRL2 = 0x03, CTRL5 = 0x06, CTRL7 = 0x08, AX_L = 0x35, RESET = 0x60 };

static bool begin() {
  Wire.begin(SDA_PIN, SCL_PIN);
  Wire.setClock(400000);
#ifdef ARDUINO_ADAFRUIT_MATRIXPORTAL_ESP32S3
  addr = 0x19;
  uint8_t id;
  ok = rd(0x0f, &id, 1) && id == 0x33 && wr(0x23, 0x98) && wr(0x20, 0x57);  // BDU, ±4 g, high resolution, 100 Hz
  Serial.printf("LIS3DH at 0x19: %s\n", ok ? "ok" : "not found");
  return ok;
#else
  const uint8_t cands[] = {0x6B, 0x6A};
  for (uint8_t a : cands) {
    addr = a;
    uint8_t id = 0;
    if (rd(WHO_AM_I, &id, 1) && id == 0x05) {
      wr(RESET, 0xB0);
      delay(20);
      bool good = wr(CTRL1, 0x40)        // address auto-increment, little endian
                  && wr(CTRL2, 0x16)     // accel +-4 g, ODR 125 Hz
                  && wr(CTRL5, 0x01)     // accel low-pass on
                  && wr(CTRL7, 0x01);    // accel enable (gyro off)
      delay(20);
      ok = good;
      Serial.printf("QMI8658 at 0x%02X: %s\n", a, ok ? "ok" : "config failed");
      return ok;
    }
  }
  addr = 0;
  ok = false;
  Serial.println("QMI8658 not found: IMU features disabled");
  return false;
#endif
}

// call often; dt in seconds
static void update(float dt) {
  if (!ok) return;
  uint8_t b[6];
#ifdef ARDUINO_ADAFRUIT_MATRIXPORTAL_ESP32S3
  if (!rd(0x28 | 0x80, b, 6)) return;  // LIS3DH auto-increment, 12-bit left aligned
  for (int i = 0; i < 3; i++) raw[i] = ((int16_t)(b[2*i] | (b[2*i+1] << 8)) / 16) * 0.002f;
#else
  if (!rd(AX_L, b, 6)) return;
  for (int i = 0; i < 3; i++) raw[i] = (int16_t)(b[2 * i] | (b[2 * i + 1] << 8)) * (1.f / 8192.f);  // 4 g range
#endif
  lastRead = millis();
  if (!primed) { memcpy(lp, raw, sizeof(lp)); primed = true; }
  float k = dt / (0.15f + dt);
  for (int i = 0; i < 3; i++) lp[i] += (raw[i] - lp[i]) * k;
}

static void toPanel(const float* s, float* o) {
  for (int r = 0; r < 3; r++) o[r] = cal.m[r][0] * s[0] + cal.m[r][1] * s[1] + cal.m[r][2] * s[2];
}
// "down" in the panel frame (an accelerometer at rest reads +1 g UP, so negate), in g.
// smooth=true uses the low-passed value (orientation), false the raw one (sloshing, shakes).
static void gravityPanel(float* g, bool smooth) {
  float t[3];
  toPanel(smooth ? lp : raw, t);
  g[0] = -t[0]; g[1] = -t[1]; g[2] = -t[2];
  int turns = ((cal.magic == CAL_MAGIC ? 0 : DEFAULT_TURNS) + offset) & 3;
  for (int k = 0; k < turns; k++) { float x = g[0]; g[0] = -g[1]; g[1] = x; }  // quarter turn in the panel plane
}

static bool calibrated() { return cal.magic == CAL_MAGIC; }
// Total acceleration (low-passed), g: about 1 when the sensor is working and the panel is still.
static float magnitude() { return sqrtf(lp[0] * lp[0] + lp[1] * lp[1] + lp[2] * lp[2]); }
// 0 not found at boot, 1 found but no readings for 2 s, 2 readings but not near 1 g, 3 working
static int health() {
  if (!ok) return 0;
  if (!lastRead || millis() - lastRead > 2000) return 1;
  const float m = magnitude();
  return m > 0.6f && m < 1.4f ? 3 : 2;
}

static void norm(float* v) {
  float l = sqrtf(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]);
  if (l > 1e-6f) { v[0] /= l; v[1] /= l; v[2] /= l; }
}

// Step 1: panel standing upright in normal landscape (rotation 0). Gravity = +Y.
static bool calStep1() {
  if (!ok) return false;
  for (int i = 0; i < 3; i++) cal.a1[i] = -lp[i];
  norm(cal.a1);
  cal.step1 = 1;
  return true;
}
// Step 2: panel lying flat, screen facing up. Gravity = +Z (into the screen).
static bool calStep2() {
  if (!ok || !cal.step1) return false;
  float y[3] = {cal.a1[0], cal.a1[1], cal.a1[2]};
  float z[3] = {-lp[0], -lp[1], -lp[2]};
  norm(z);
  float d = z[0] * y[0] + z[1] * y[1] + z[2] * y[2];
  if (fabsf(d) > 0.5f) return false;   // the two poses weren't ~90 degrees apart
  for (int i = 0; i < 3; i++) z[i] -= d * y[i];
  norm(z);
  float x[3] = {y[1] * z[2] - y[2] * z[1], y[2] * z[0] - y[0] * z[2], y[0] * z[1] - y[1] * z[0]};  // X = Y x Z
  for (int i = 0; i < 3; i++) { cal.m[0][i] = x[i]; cal.m[1][i] = y[i]; cal.m[2][i] = z[i]; }
  cal.magic = CAL_MAGIC;
  cal.step1 = 0;
  return true;
}

}  // namespace imu
