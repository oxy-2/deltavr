#pragma once

#include <stdint.h>

struct ControllerAnalog {
  int16_t  joyX;       // -32767..32767 (ain2, ginfull tmr x)
  int16_t  joyY;       // -32767..32767 (ain3, ginfull tmr y)
  uint16_t trigger;    // 0..65535 (ain0, ss49e hall trigger 1)
  uint16_t grip;       // 0..65535 (ain1, ss49e hall trigger 2)
  int16_t  raw[4];     // latest raw 16-bit ads1115 counts
};

// non-blocking 4-channel ads1115 driver cycling ain0..ain3 at 860 sps
class Ads1115Reader {
public:
  bool begin(uint8_t i2cAddr);
  bool isOk() const { return ok_; }

  // records resting stick center and hall baseline right after power-on
  void calibrateCenter(uint8_t sweeps = 8);

  // call every main loop tick; advances one channel whenever conversion finishes
  void poll(uint32_t nowUs);

  const ControllerAnalog& values() const { return state_; }

private:
  void startConversion(uint8_t channel);
  bool readConversion(int16_t& out);
  void updateNormalized();

  uint8_t addr_ = 0x48;
  bool ok_ = false;
  uint8_t curCh_ = 0;
  uint32_t convStartUs_ = 0;

  // defaults assume 3.3v rail with +/-4.096v pga (125uv/lsb -> ~13200 counts at 1.65v midpoint)
  int16_t centerX_ = 13200;
  int16_t centerY_ = 13200;
  int16_t restTrig_ = 13200;
  int16_t restGrip_ = 13200;

  ControllerAnalog state_ = {};
};
