#pragma once

#include <stdint.h>

// spi driver for the gt-24 (nrf24l01+ pa/lna) using nordic enhanced shockburst at 2 mbps
class Nrf24Radio {
public:
  // headset mode: listens on pipe 1 (full 5-byte address) and pipe 2 (shared upper 4 bytes + lsb)
  bool beginRx(uint8_t csnPin, uint8_t cePin, uint8_t channel,
               const uint8_t pipe1Addr[5], uint8_t pipe2Lsb);

  // controller mode: transmits to a single 5-byte address with auto-ack and ack payloads
  bool beginTx(uint8_t csnPin, uint8_t cePin, uint8_t channel,
               const uint8_t txAddr[5]);

  bool isOk() const { return ok_; }

  // prx helpers (headset)
  bool available(uint8_t* pipeOut = nullptr);
  uint8_t readPacket(void* dst, uint8_t maxLen);
  void preloadAck(uint8_t pipe, const void* data, uint8_t len);

  // ptx helper (controllers): returns true on ack, optionally fills ackOut with headset sync payload
  bool sendPacket(const void* data, uint8_t len,
                  void* ackOut = nullptr, uint8_t maxAckLen = 0, uint8_t* ackLenOut = nullptr);

  void powerDown();
  void powerUp();

private:
  bool initCommon(uint8_t csnPin, uint8_t cePin, uint8_t channel);
  uint8_t readReg(uint8_t reg);
  void writeReg(uint8_t reg, uint8_t val);
  void writeRegBuf(uint8_t reg, const uint8_t* buf, uint8_t len);
  uint8_t sendCmd(uint8_t cmd);

  uint8_t csnPin_ = 0;
  uint8_t cePin_ = 0;
  bool ok_ = false;
  bool isRx_ = false;
};
