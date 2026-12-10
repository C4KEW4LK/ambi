// Optional ambient light sensor on the shared I2C bus.
#pragma once
#include <Wire.h>
#include <math.h>

namespace ambient {
enum Sensor { OFF, BH1750, VEML7700 };
static Sensor sensor = OFF;
static uint8_t address = 0;
static float lux = -1, scale = 1;
static uint32_t nextRead = 0;

static void select(Sensor choice) {
  sensor = choice;
  address = 0;
  lux = -1;
  scale = 1;
  nextRead = millis();
}

static bool start(uint8_t addr) {
  Wire.beginTransmission(addr);
  if (sensor == BH1750) Wire.write(0x10);  // continuous high-resolution mode
  else {
    Wire.write(0x00);  // ALS configuration, little endian
    Wire.write(0x00);  // gain 1, integration time 100 ms, power on
    Wire.write(0x00);
  }
  return Wire.endTransmission() == 0;
}

static void update() {
  uint32_t now = millis();
  if (sensor == OFF || (int32_t)(now - nextRead) < 0) return;
  if (!address) {
    if (sensor == BH1750) {
      if (start(0x23)) address = 0x23;
      else if (start(0x5c)) address = 0x5c;
    } else if (start(0x10)) address = 0x10;
    nextRead = now + (address ? 500 : 5000);
    return;
  }
  nextRead = now + 500;
  bool ready = true;
  if (sensor == VEML7700) {
    Wire.beginTransmission(address);
    Wire.write(0x04);  // ALS data
    ready = Wire.endTransmission(false) == 0;
  }
  if (!ready || Wire.requestFrom((int)address, 2) != 2) {
    select(sensor);
    nextRead = now + 5000;
    return;
  }
  int a = Wire.read(), b = Wire.read();
  float sample = sensor == BH1750 ? ((a << 8) | b) / 1.2f : ((b << 8) | a) * 0.0576f;
  lux = lux < 0 ? sample : lux + 0.25f * (sample - lux);
  scale = 0.1f + 0.9f * sqrtf(fminf(lux / 500.f, 1.f));
}
}
