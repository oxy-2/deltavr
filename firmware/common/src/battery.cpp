#include "battery.h"

#include <Arduino.h>
#include <nrf.h>

namespace {

// single-cell lipo open-circuit discharge curve (103048 1500mah)
struct CurvePoint {
  int16_t mv;
  uint8_t pct;
};

constexpr CurvePoint kLipoCurve[] = {
  { 4200, 100 }, { 4120, 95 }, { 4050, 88 }, { 3980, 80 },
  { 3910,  70 }, { 3850, 60 }, { 3800, 50 }, { 3760, 40 },
  { 3720,  30 }, { 3680, 20 }, { 3620, 12 }, { 3540,  6 },
  { 3420,   2 }, { 3300,  0 },
};

constexpr uint32_t SAMPLE_INTERVAL_MS = 2500UL;

} // namespace

void BatteryMonitor::begin() {
  lastSampleMs_ = 0;
  poll(millis());
}

int32_t BatteryMonitor::sampleVddhMv() {
  volatile int16_t sampleBuf = 0;

  NRF_SAADC->ENABLE = SAADC_ENABLE_ENABLE_Enabled << SAADC_ENABLE_ENABLE_Pos;
  NRF_SAADC->RESOLUTION = SAADC_RESOLUTION_VAL_12bit << SAADC_RESOLUTION_VAL_Pos;
  NRF_SAADC->OVERSAMPLE = SAADC_OVERSAMPLE_OVERSAMPLE_Over8x << SAADC_OVERSAMPLE_OVERSAMPLE_Pos;

  // vddhdiv5 divides battery rail by 5; gain 1/2 against 0.6v internal ref gives 0..6.0v full scale
  NRF_SAADC->CH[0].PSELP = SAADC_CH_PSELP_PSELP_VDDHDIV5 << SAADC_CH_PSELP_PSELP_Pos;
  NRF_SAADC->CH[0].PSELN = SAADC_CH_PSELN_PSELN_NC << SAADC_CH_PSELN_PSELN_Pos;
  NRF_SAADC->CH[0].CONFIG =
      (SAADC_CH_CONFIG_RESP_Bypass    << SAADC_CH_CONFIG_RESP_Pos) |
      (SAADC_CH_CONFIG_RESN_Bypass    << SAADC_CH_CONFIG_RESN_Pos) |
      (SAADC_CH_CONFIG_GAIN_Gain1_2   << SAADC_CH_CONFIG_GAIN_Pos) |
      (SAADC_CH_CONFIG_REFSEL_Internal << SAADC_CH_CONFIG_REFSEL_Pos) |
      (SAADC_CH_CONFIG_TACQ_20us      << SAADC_CH_CONFIG_TACQ_Pos) |
      (SAADC_CH_CONFIG_MODE_SE        << SAADC_CH_CONFIG_MODE_Pos) |
      (SAADC_CH_CONFIG_BURST_Enabled  << SAADC_CH_CONFIG_BURST_Pos);

  NRF_SAADC->RESULT.PTR = reinterpret_cast<uint32_t>(&sampleBuf);
  NRF_SAADC->RESULT.MAXCNT = 1;

  NRF_SAADC->EVENTS_STARTED = 0;
  NRF_SAADC->EVENTS_END = 0;
  NRF_SAADC->TASKS_START = 1;
  uint32_t t0 = micros();
  while (!NRF_SAADC->EVENTS_STARTED && (micros() - t0 < 2000UL)) {}

  NRF_SAADC->TASKS_SAMPLE = 1;
  t0 = micros();
  while (!NRF_SAADC->EVENTS_END && (micros() - t0 < 4000UL)) {}

  NRF_SAADC->TASKS_STOP = 1;
  NRF_SAADC->ENABLE = SAADC_ENABLE_ENABLE_Disabled << SAADC_ENABLE_ENABLE_Pos;

  int32_t raw = sampleBuf;
  if (raw < 0) raw = 0;
  // full scale = 0.6v * 2 * 5 = 6000mv across 4096 counts
  return (raw * 6000L) / 4096L;
}

uint8_t BatteryMonitor::mvToPercent(int32_t mv) const {
  if (mv >= kLipoCurve[0].mv) return 100;
  constexpr size_t N = sizeof(kLipoCurve) / sizeof(kLipoCurve[0]);
  if (mv <= kLipoCurve[N - 1].mv) return 0;

  for (size_t i = 0; i + 1 < N; ++i) {
    if (mv <= kLipoCurve[i].mv && mv >= kLipoCurve[i + 1].mv) {
      int32_t spanMv = kLipoCurve[i].mv - kLipoCurve[i + 1].mv;
      int32_t spanPct = kLipoCurve[i].pct - kLipoCurve[i + 1].pct;
      int32_t num = (mv - kLipoCurve[i + 1].mv) * spanPct;
      return static_cast<uint8_t>(kLipoCurve[i + 1].pct + (num + spanMv / 2) / spanMv);
    }
  }
  return 0;
}

void BatteryMonitor::poll(uint32_t nowMs) {
  usbPresent_ = (NRF_POWER->USBREGSTATUS & POWER_USBREGSTATUS_VBUSDETECT_Msk) != 0;

  if (lastSampleMs_ != 0 && (nowMs - lastSampleMs_ < SAMPLE_INTERVAL_MS)) {
    return;
  }
  lastSampleMs_ = nowMs;

  int32_t mv = sampleVddhMv();

  // while usb is plugged in, vddh reads the 5v bus instead of the lipo cell
  if (usbPresent_ || mv > 4350) {
    return;
  }

  if (batMv_ == 0) {
    batMv_ = mv;
  } else {
    batMv_ = (batMv_ * 3 + mv + 2) / 4;
  }

  uint8_t nextPct = mvToPercent(batMv_);
  if (!hasValidPct_) {
    pct_ = nextPct;
    hasValidPct_ = true;
  } else if (nextPct < pct_ || nextPct > pct_ + 2) {
    pct_ = nextPct;
  }
}
