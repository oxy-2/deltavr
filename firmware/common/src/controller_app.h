#pragma once

#include <stdint.h>

#include "ads1115.h"
#include "battery.h"
#include "imu_fusion.h"
#include "lsm6dsv.h"
#include "nrf24.h"
#include "protocol.h"

// board-level differences between left and mirrored right controller pcbs
struct ControllerConfig {
  deltavr::ControllerSide side;
  const uint8_t* txAddress;
  bool invertJoyX;
  bool rotateImu180Z;
};

class DeltaController {
public:
  explicit DeltaController(const ControllerConfig& cfg);

  void begin();
  void loop();

private:
  uint8_t readButtonsDebounced(uint32_t nowMs, uint16_t trigVal, uint16_t gripVal);
  void updateIrConstellation(uint32_t nowUs, uint32_t nowMs);
  void enterSystemOff();
  void handleSerial(uint32_t nowMs);
  void printStatus();

  ControllerConfig cfg_;
  Lsm6dsv imu_;
  ImuFusion fusion_;
  Nrf24Radio radio_;
  Ads1115Reader adc_;
  BatteryMonitor battery_;

  ImuSample lastImu_ = {};
  uint32_t lastImuUs_ = 0;
  uint32_t lastTxUs_ = 0;
  uint32_t lastAckMs_ = 0;
  uint32_t lastActiveMs_ = 0;
  uint16_t seq_ = 0;
  uint32_t txOkCount_ = 0;
  uint32_t txFailCount_ = 0;

  // debounced button states (f1, f2, s1, joy)
  uint8_t btnRaw_[4] = {};
  uint8_t btnStable_[4] = {};
  uint32_t btnChangedMs_[4] = {};
  bool trigLatch_ = false;
  bool gripLatch_ = false;

  // ir constellation control synced from headset ack payloads
  uint8_t irDuty_ = 160;
  bool irStrobeMode_ = false;
  uint32_t strobeOriginUs_ = 0;

  char cmdBuf_[64] = {};
  uint8_t cmdLen_ = 0;
};
