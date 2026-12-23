#include "lsm6dsv.h"

#include <Arduino.h>
#include <SPI.h>

namespace {

constexpr uint8_t REG_WHO_AM_I    = 0x0F;
constexpr uint8_t REG_CTRL1       = 0x10;
constexpr uint8_t REG_CTRL2       = 0x11;
constexpr uint8_t REG_CTRL3       = 0x12;
constexpr uint8_t REG_CTRL6       = 0x15;
constexpr uint8_t REG_CTRL8       = 0x17;
constexpr uint8_t REG_STATUS      = 0x1E;
constexpr uint8_t REG_OUTX_L_G    = 0x22;

constexpr uint8_t EXPECTED_WHOAMI = 0x70; // lsm6dsv16x / lsm6dsv family id

// +/-8g accel (0.244 mg/lsb) and +/-2000 dps gyro (70 mdps/lsb)
constexpr float ACCEL_G_PER_LSB   = 0.000244f;
constexpr float GYRO_DPS_PER_LSB  = 0.070f;

// 8 mhz spi mode 3 is well within the lsm6dsv16x 10 mhz limit
const SPISettings kImuSpi(8000000UL, MSBFIRST, SPI_MODE3);

int16_t le16(const uint8_t* p) {
  return static_cast<int16_t>(static_cast<uint16_t>(p[0]) | (static_cast<uint16_t>(p[1]) << 8));
}

} // namespace

uint8_t Lsm6dsv::readReg(uint8_t reg) {
  SPI.beginTransaction(kImuSpi);
  digitalWrite(csPin_, LOW);
  SPI.transfer(static_cast<uint8_t>(reg | 0x80u));
  uint8_t v = SPI.transfer(0x00);
  digitalWrite(csPin_, HIGH);
  SPI.endTransaction();
  return v;
}

void Lsm6dsv::writeReg(uint8_t reg, uint8_t val) {
  SPI.beginTransaction(kImuSpi);
  digitalWrite(csPin_, LOW);
  SPI.transfer(static_cast<uint8_t>(reg & 0x7Fu));
  SPI.transfer(val);
  digitalWrite(csPin_, HIGH);
  SPI.endTransaction();
}

void Lsm6dsv::readBurst(uint8_t startReg, uint8_t* buf, uint8_t len) {
  SPI.beginTransaction(kImuSpi);
  digitalWrite(csPin_, LOW);
  SPI.transfer(static_cast<uint8_t>(startReg | 0x80u));
  for (uint8_t i = 0; i < len; ++i) {
    buf[i] = SPI.transfer(0x00);
  }
  digitalWrite(csPin_, HIGH);
  SPI.endTransaction();
}

bool Lsm6dsv::begin(uint8_t csPin) {
  csPin_ = csPin;
  pinMode(csPin_, OUTPUT);
  digitalWrite(csPin_, HIGH);
  delay(5);

  whoAmI_ = readReg(REG_WHO_AM_I);
  if (whoAmI_ != EXPECTED_WHOAMI) {
    ok_ = false;
    return false;
  }

  // software reset, then wait for internal boot to complete
  writeReg(REG_CTRL3, 0x01);
  delay(15);

  // bdu (bit 6) prevents torn high/low reads; if_inc (bit 2) enables burst reads
  writeReg(REG_CTRL3, 0x44);

  // high-performance 240 hz odr for both accel (ctrl1) and gyro (ctrl2)
  writeReg(REG_CTRL1, 0x07);
  writeReg(REG_CTRL2, 0x07);

  // +/-2000 dps gyro full scale, +/-8g accel full scale
  writeReg(REG_CTRL6, 0x04);
  writeReg(REG_CTRL8, 0x02);

  ok_ = true;
  return true;
}

bool Lsm6dsv::dataReady() {
  if (!ok_) return false;
  uint8_t st = readReg(REG_STATUS);
  return (st & 0x03u) == 0x03u;
}

bool Lsm6dsv::readSample(ImuSample& out) {
  if (!ok_) return false;

  // 0x22..0x27 gyro xyz followed directly by 0x28..0x2d accel xyz
  uint8_t raw[12];
  readBurst(REG_OUTX_L_G, raw, sizeof(raw));

  out.gx = static_cast<float>(le16(&raw[0])) * GYRO_DPS_PER_LSB - gyroBiasX_;
  out.gy = static_cast<float>(le16(&raw[2])) * GYRO_DPS_PER_LSB - gyroBiasY_;
  out.gz = static_cast<float>(le16(&raw[4])) * GYRO_DPS_PER_LSB - gyroBiasZ_;

  out.ax = static_cast<float>(le16(&raw[6]))  * ACCEL_G_PER_LSB;
  out.ay = static_cast<float>(le16(&raw[8]))  * ACCEL_G_PER_LSB;
  out.az = static_cast<float>(le16(&raw[10])) * ACCEL_G_PER_LSB;
  return true;
}

void Lsm6dsv::calibrateGyro(uint16_t sampleCount) {
  if (!ok_ || sampleCount == 0) return;

  float sx = 0.0f;
  float sy = 0.0f;
  float sz = 0.0f;
  uint16_t taken = 0;
  uint32_t deadline = millis() + 2500UL;

  while (taken < sampleCount && millis() < deadline) {
    if (!dataReady()) {
      delayMicroseconds(500);
      continue;
    }
    uint8_t raw[6];
    readBurst(REG_OUTX_L_G, raw, sizeof(raw));
    sx += static_cast<float>(le16(&raw[0])) * GYRO_DPS_PER_LSB;
    sy += static_cast<float>(le16(&raw[2])) * GYRO_DPS_PER_LSB;
    sz += static_cast<float>(le16(&raw[4])) * GYRO_DPS_PER_LSB;
    ++taken;
  }

  if (taken > 0) {
    float inv = 1.0f / static_cast<float>(taken);
    gyroBiasX_ = sx * inv;
    gyroBiasY_ = sy * inv;
    gyroBiasZ_ = sz * inv;
  }
}
