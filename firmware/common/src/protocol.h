#pragma once

#include <stddef.h>
#include <stdint.h>

namespace deltavr {

enum ControllerSide : uint8_t {
  SIDE_LEFT  = 0,
  SIDE_RIGHT = 1,
};

// button bitmask shared across rf packets and usb telemetry
enum ButtonMask : uint8_t {
  BTN_BIT_F1      = (1u << 0), // primary face button
  BTN_BIT_F2      = (1u << 1), // secondary face button
  BTN_BIT_S1      = (1u << 2), // system / menu
  BTN_BIT_JOY     = (1u << 3), // stick click
  BTN_BIT_TRIG    = (1u << 4), // digital threshold on hall trigger 1
  BTN_BIT_GRIP    = (1u << 5), // digital threshold on hall trigger 2
};

// controller -> headset esb payload (30 bytes, fits in one 32-byte nrf24 frame)
struct __attribute__((packed)) ControllerPacket {
  uint8_t  magic;        // 0xD4
  uint8_t  side;         // SIDE_LEFT or SIDE_RIGHT
  uint16_t seq;          // monotonic packet counter
  int16_t  qw;           // unit quaternion scaled by 32767
  int16_t  qx;
  int16_t  qy;
  int16_t  qz;
  int16_t  gyroX;        // deg/s * 16 for host prediction
  int16_t  gyroY;
  int16_t  gyroZ;
  int16_t  joyX;         // signed normalized -32767..32767
  int16_t  joyY;
  uint16_t trigger;      // unsigned normalized 0..65535 (hall sensor 1)
  uint16_t grip;         // unsigned normalized 0..65535 (hall sensor 2)
  uint8_t  buttons;      // ButtonMask bits
  uint8_t  batteryPct;   // 0..100, 255 if usb-only/unknown
  uint16_t crc16;        // ccitt crc over preceding bytes
};

static_assert(sizeof(ControllerPacket) == 30, "ControllerPacket must be 30 bytes to fit inside 32-byte nRF24 payload");

// headset -> controller ack payload (6 bytes, piggybacked on esb auto-ack)
struct __attribute__((packed)) AckSyncPacket {
  uint8_t  magic;        // 0xA5
  uint8_t  irDuty;       // 0..255 pwm duty for 850nm tracking constellation
  uint16_t frameTick;    // headset frame counter for camera-led strobe alignment
  uint8_t  flags;        // bit 0 = recenter gyro bias, bit 1 = strobe mode
  uint8_t  checksum;     // simple xor over first 5 bytes
};

static_assert(sizeof(AckSyncPacket) == 6, "AckSyncPacket must be 6 bytes");

// compact per-controller slice inside the usb telemetry packet
struct __attribute__((packed)) UsbControllerState {
  uint8_t  connected;    // 1 if packet received within timeout window
  uint8_t  buttons;
  uint8_t  batteryPct;
  uint8_t  reserved;
  int16_t  qw;
  int16_t  qx;
  int16_t  qy;
  int16_t  qz;
  int16_t  joyX;
  int16_t  joyY;
  uint16_t trigger;
  uint16_t grip;
};

// headset -> pc usb cdc binary frame (64 bytes, fits in one full-speed usb packet)
struct __attribute__((packed)) UsbTelemetryFrame {
  uint8_t  sync0;        // 0xAA
  uint8_t  sync1;        // 0x55
  uint8_t  version;      // 1
  uint8_t  flags;        // bit 0 = hmd imu ok, bit 1 = radio ok
  uint32_t timestampUs;
  int16_t  hmdQw;
  int16_t  hmdQx;
  int16_t  hmdQy;
  int16_t  hmdQz;
  int16_t  hmdGyroX;     // deg/s * 16
  int16_t  hmdGyroY;
  int16_t  hmdGyroZ;
  UsbControllerState left;
  UsbControllerState right;
  uint16_t crc16;
};

static_assert(sizeof(UsbTelemetryFrame) == 64, "UsbTelemetryFrame must be 64 bytes");

constexpr uint8_t CTRL_PKT_MAGIC = 0xD4;
constexpr uint8_t ACK_PKT_MAGIC  = 0xA5;
constexpr uint8_t USB_SYNC_0     = 0xAA;
constexpr uint8_t USB_SYNC_1     = 0x55;
constexpr uint8_t ACK_FLAG_RECAL = (1u << 0);
constexpr uint8_t ACK_FLAG_STROBE = (1u << 1);

inline uint16_t crc16Ccitt(const uint8_t* data, size_t len) {
  uint16_t crc = 0xFFFFu;
  for (size_t i = 0; i < len; ++i) {
    crc ^= static_cast<uint16_t>(data[i]) << 8;
    for (uint8_t b = 0; b < 8; ++b) {
      if (crc & 0x8000u) crc = static_cast<uint16_t>((crc << 1) ^ 0x1021u);
      else               crc = static_cast<uint16_t>(crc << 1);
    }
  }
  return crc;
}

inline uint8_t ackChecksum(const AckSyncPacket& p) {
  const uint8_t* raw = reinterpret_cast<const uint8_t*>(&p);
  uint8_t x = 0;
  for (size_t i = 0; i < sizeof(AckSyncPacket) - 1; ++i) x ^= raw[i];
  return x;
}

inline int16_t floatToQ15(float v) {
  if (v > 1.0f)  v = 1.0f;
  if (v < -1.0f) v = -1.0f;
  return static_cast<int16_t>(v * 32767.0f);
}

} // namespace deltavr
