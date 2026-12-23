#pragma once

#include <stdint.h>

struct ImuSample {
  float ax; // g
  float ay;
  float az;
  float gx; // deg/s (bias-corrected)
  float gy;
  float gz;
};

class Lsm6dsv {
public:
  bool begin(uint8_t csPin);
  bool isOk() const { return ok_; }
  uint8_t whoAmI() const { return whoAmI_; }

  bool dataReady();
  bool readSample(ImuSample& out);

  // accumulates stationary gyro samples to zero out temperature/part bias
  void calibrateGyro(uint16_t sampleCount = 200);

private:
  uint8_t readReg(uint8_t reg);
  void writeReg(uint8_t reg, uint8_t val);
  void readBurst(uint8_t startReg, uint8_t* buf, uint8_t len);

  uint8_t csPin_ = 0;
  uint8_t whoAmI_ = 0;
  bool ok_ = false;

  float gyroBiasX_ = 0.0f;
  float gyroBiasY_ = 0.0f;
  float gyroBiasZ_ = 0.0f;
};
