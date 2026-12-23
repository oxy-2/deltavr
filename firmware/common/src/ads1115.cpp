#include "ads1115.h"

#include <Arduino.h>
#include <Wire.h>

namespace {

constexpr uint8_t REG_CONVERSION = 0x00;
constexpr uint8_t REG_CONFIG     = 0x01;

// 860 sps conversion takes ~1.16ms; 1.5ms wait keeps reads clean without polling status over i2c
constexpr uint32_t CONV_WAIT_US  = 1500UL;

// ginfull tmr stick travels roughly +/-1.1v around 1.65v (~8800 counts at 125uv/lsb)
constexpr int32_t STICK_SPAN     = 8800L;
constexpr int32_t STICK_DEADZONE = 360L;

// ss49e outputs ~1.65v at rest and swings ~0.9v (~7200 counts) as the magnet approaches
constexpr int32_t HALL_SPAN      = 7200L;
constexpr int32_t HALL_DEADZONE  = 280L;

int16_t normalizeAxis(int32_t raw, int32_t center) {
  int32_t delta = raw - center;
  if (delta > -STICK_DEADZONE && delta < STICK_DEADZONE) return 0;

  int32_t sign = (delta > 0) ? 1 : -1;
  int32_t mag = (delta > 0 ? delta : -delta) - STICK_DEADZONE;
  int32_t effSpan = STICK_SPAN - STICK_DEADZONE;
  if (mag > effSpan) mag = effSpan;

  return static_cast<int16_t>((sign * mag * 32767L) / effSpan);
}

uint16_t normalizeHall(int32_t raw, int32_t rest) {
  // abs(delta) handles either magnet pole orientation against the ss49e face
  int32_t delta = raw - rest;
  if (delta < 0) delta = -delta;
  if (delta <= HALL_DEADZONE) return 0;

  int32_t mag = delta - HALL_DEADZONE;
  int32_t effSpan = HALL_SPAN - HALL_DEADZONE;
  if (mag > effSpan) mag = effSpan;

  return static_cast<uint16_t>((mag * 65535L) / effSpan);
}

} // namespace

bool Ads1115Reader::begin(uint8_t i2cAddr) {
  addr_ = i2cAddr;
  Wire.beginTransmission(addr_);
  if (Wire.endTransmission() != 0) {
    ok_ = false;
    return false;
  }

  ok_ = true;
  curCh_ = 0;
  startConversion(curCh_);
  return true;
}

void Ads1115Reader::startConversion(uint8_t channel) {
  // single-shot start (bit 15), single-ended mux (4 + ch), +/-4.096v pga (001), 860 sps (111), comp off
  uint16_t mux = static_cast<uint16_t>((4u + (channel & 0x03u)) << 12);
  uint16_t cfg = static_cast<uint16_t>(0x8000u | mux | 0x0200u | 0x0100u | 0x00E0u | 0x0003u);

  Wire.beginTransmission(addr_);
  Wire.write(REG_CONFIG);
  Wire.write(static_cast<uint8_t>(cfg >> 8));
  Wire.write(static_cast<uint8_t>(cfg & 0xFFu));
  Wire.endTransmission();

  convStartUs_ = micros();
}

bool Ads1115Reader::readConversion(int16_t& out) {
  Wire.beginTransmission(addr_);
  Wire.write(REG_CONVERSION);
  if (Wire.endTransmission(false) != 0) return false;

  if (Wire.requestFrom(static_cast<int>(addr_), 2) != 2) return false;
  uint8_t hi = static_cast<uint8_t>(Wire.read());
  uint8_t lo = static_cast<uint8_t>(Wire.read());
  out = static_cast<int16_t>((static_cast<uint16_t>(hi) << 8) | lo);
  return true;
}

void Ads1115Reader::calibrateCenter(uint8_t sweeps) {
  if (!ok_ || sweeps == 0) return;

  int32_t sums[4] = { 0, 0, 0, 0 };
  for (uint8_t s = 0; s < sweeps; ++s) {
    for (uint8_t ch = 0; ch < 4; ++ch) {
      startConversion(ch);
      delayMicroseconds(CONV_WAIT_US + 300UL);
      int16_t v = 0;
      if (readConversion(v)) {
        sums[ch] += v;
        state_.raw[ch] = v;
      }
    }
  }

  restTrig_ = static_cast<int16_t>(sums[0] / sweeps);
  restGrip_ = static_cast<int16_t>(sums[1] / sweeps);
  centerX_  = static_cast<int16_t>(sums[2] / sweeps);
  centerY_  = static_cast<int16_t>(sums[3] / sweeps);

  curCh_ = 0;
  startConversion(curCh_);
  updateNormalized();
}

void Ads1115Reader::poll(uint32_t nowUs) {
  if (!ok_) return;
  if (nowUs - convStartUs_ < CONV_WAIT_US) return;

  int16_t val = 0;
  if (readConversion(val)) {
    state_.raw[curCh_] = val;
  }

  curCh_ = static_cast<uint8_t>((curCh_ + 1u) & 0x03u);
  startConversion(curCh_);

  if (curCh_ == 0) {
    updateNormalized();
  }
}

void Ads1115Reader::updateNormalized() {
  state_.trigger = normalizeHall(state_.raw[0], restTrig_);
  state_.grip    = normalizeHall(state_.raw[1], restGrip_);
  state_.joyX    = normalizeAxis(state_.raw[2], centerX_);
  state_.joyY    = normalizeAxis(state_.raw[3], centerY_);
}
