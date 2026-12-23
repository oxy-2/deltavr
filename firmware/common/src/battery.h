#pragma once

#include <stdint.h>

// measures controller lipo voltage internally via nrf52840 saadc vddhdiv5 (no external divider)
class BatteryMonitor {
public:
  void begin();
  void poll(uint32_t nowMs);

  bool isUsbPresent() const { return usbPresent_; }
  bool hasValidPercent() const { return hasValidPct_; }
  uint8_t percent() const { return hasValidPct_ ? pct_ : 255u; }
  int32_t millivolts() const { return batMv_; }

private:
  int32_t sampleVddhMv();
  uint8_t mvToPercent(int32_t mv) const;

  bool usbPresent_ = false;
  bool hasValidPct_ = false;
  uint8_t pct_ = 0;
  int32_t batMv_ = 0;
  uint32_t lastSampleMs_ = 0;
};
