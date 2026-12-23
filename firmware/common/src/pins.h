#pragma once

#include <stdint.h>

// nrf52840 physical pin index (port 0 = 0..31, port 1 = 32..47) used by adafruit:nrf52:pca10056
constexpr uint8_t nrfPin(uint8_t port, uint8_t num) {
  return static_cast<uint8_t>(port * 32u + num);
}

namespace pins {

// nice!nano 3.3v ldo enable (keep high so external sensors stay powered) and onboard blue led
constexpr uint8_t EXT_VCC     = nrfPin(0, 13);
constexpr uint8_t BOARD_LED   = nrfPin(0, 15);

// shared spi bus on all three boards (gt-24 nrf24l01+ and lsm6dsv16xtr)
constexpr uint8_t SPI_SCK     = nrfPin(1, 15);
constexpr uint8_t SPI_MOSI    = nrfPin(1, 13);
constexpr uint8_t SPI_MISO    = nrfPin(0, 29);

// gt-24 nrf24l01+ radio
constexpr uint8_t NRF24_CSN   = nrfPin(1, 11);
constexpr uint8_t NRF24_CE    = nrfPin(1, 7);
constexpr uint8_t NRF24_IRQ   = nrfPin(1, 6);

// lsm6dsv16xtr 6-dof imu
constexpr uint8_t IMU_CS      = nrfPin(0, 2);
constexpr uint8_t IMU_INT1    = nrfPin(1, 1);
constexpr uint8_t IMU_INT2    = nrfPin(1, 2);

// headset rgb status led (5mm ragb with common pin tied to gnd through 1k resistors)
constexpr uint8_t HMD_LED_R   = nrfPin(1, 0);
constexpr uint8_t HMD_LED_G   = nrfPin(0, 24);
constexpr uint8_t HMD_LED_B   = nrfPin(0, 22);

// controller i2c bus for ads1115 (addr pin tied to gnd -> 0x48)
constexpr uint8_t ADC_SDA     = nrfPin(0, 17);
constexpr uint8_t ADC_SCL     = nrfPin(0, 20);
constexpr uint8_t ADS1115_ADDR = 0x48;

// controller momentary switches (active low to gnd, internal pull-ups enabled)
constexpr uint8_t BTN_F1      = nrfPin(0, 24); // primary face button (a / x)
constexpr uint8_t BTN_F2      = nrfPin(1, 0);  // secondary face button (b / y)
constexpr uint8_t BTN_S1      = nrfPin(0, 11); // system / menu button
constexpr uint8_t BTN_JOY     = nrfPin(0, 22); // thumbstick click

// controller ir constellation gate (irlz44n low-side switch driving 4x 850nm leds)
constexpr uint8_t IR_GATE     = nrfPin(0, 31);

} // namespace pins

namespace radio_cfg {

constexpr uint8_t RF_CHANNEL = 76; // 2476 mhz, sits above common wi-fi channels 1-11

// 5-byte esb addresses (pipes 1 and 2 share upper 4 bytes as required by nrf24l01+)
constexpr uint8_t ADDR_LEFT[5]  = { 0xD1, 0x7A, 0x56, 0x52, 0x4C };
constexpr uint8_t ADDR_RIGHT[5] = { 0xD2, 0x7A, 0x56, 0x52, 0x4C };

} // namespace radio_cfg
