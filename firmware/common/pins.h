// shared pin map for the deltavr headset and controllers
// every board runs the same nice!nano (nrf52840), so one file covers all of
// them and each device just ignores the defines it doesnt have.
//
// source is the kicad netlists. if a trace moves on a board, fix it here first.
// nrf pin = port * 32 + number, so p1.15 is 47. the PIN macro does that for us.

#pragma once

#include <stdint.h>

#define PIN(port, num) ((port) * 32 + (num))

// shared spi bus, the nrf24l01 and the lsm6dsv sit on it together
#define SPI_SCK   PIN(1, 15)  // p1.15
#define SPI_MOSI  PIN(1, 13)  // p1.13
#define SPI_MISO  PIN(0, 29)  // p0.29

// nrf24l01 radio
#define NRF24_CSN PIN(1, 11)  // p1.11
#define NRF24_CE  PIN(1, 7)   // p1.07
#define NRF24_IRQ PIN(1, 6)   // p1.06

// lsm6dsv imu
#define IMU_CS    PIN(0, 2)   // p0.02
#define IMU_INT1  PIN(1, 1)   // p1.01
#define IMU_INT2  PIN(1, 2)   // p1.02

// ---- controller only ----

// ads1115 adc, i2c, address 0x48 (addr pin tied to gnd)
#define ADC_SCL   PIN(0, 20)  // p0.20
#define ADC_SDA   PIN(0, 17)  // p0.17

// buttons, all switch to gnd
#define BTN_1     PIN(0, 24)  // p0.24
#define BTN_2     PIN(1, 0)   // p1.00
#define BTN_3     PIN(0, 11)  // p0.11
#define JOY_BTN   PIN(0, 22)  // p0.22

// three sfh4550 ir leds through one irlz44n, gate here
#define IR_GATE   PIN(0, 31)  // p0.31

// ---- headset only ----

// rgb status led
#define LED_R     PIN(1, 0)   // p1.00
#define LED_G     PIN(0, 24)  // p0.24
#define LED_B     PIN(0, 22)  // p0.22

// note: some pins are reused across boards (p1.00 is a button on the
// controller and the red led on the hmd). that's on purpose, theyre
// different boards, not the same one.
