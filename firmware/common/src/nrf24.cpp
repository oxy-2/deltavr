#include "nrf24.h"

#include <Arduino.h>
#include <SPI.h>

namespace {

constexpr uint8_t REG_CONFIG      = 0x00;
constexpr uint8_t REG_EN_AA       = 0x01;
constexpr uint8_t REG_EN_RXADDR   = 0x02;
constexpr uint8_t REG_SETUP_AW    = 0x03;
constexpr uint8_t REG_SETUP_RETR  = 0x04;
constexpr uint8_t REG_RF_CH       = 0x05;
constexpr uint8_t REG_RF_SETUP    = 0x06;
constexpr uint8_t REG_STATUS      = 0x07;
constexpr uint8_t REG_RX_ADDR_P0  = 0x0A;
constexpr uint8_t REG_RX_ADDR_P1  = 0x0B;
constexpr uint8_t REG_RX_ADDR_P2  = 0x0C;
constexpr uint8_t REG_TX_ADDR     = 0x10;
constexpr uint8_t REG_FIFO_STATUS = 0x17;
constexpr uint8_t REG_DYNPD       = 0x1C;
constexpr uint8_t REG_FEATURE     = 0x1D;

constexpr uint8_t CMD_R_REGISTER    = 0x00;
constexpr uint8_t CMD_W_REGISTER    = 0x20;
constexpr uint8_t CMD_R_RX_PL_WID   = 0x60;
constexpr uint8_t CMD_R_RX_PAYLOAD  = 0x61;
constexpr uint8_t CMD_W_TX_PAYLOAD  = 0xA0;
constexpr uint8_t CMD_W_ACK_PAYLOAD = 0xA8;
constexpr uint8_t CMD_FLUSH_TX      = 0xE1;
constexpr uint8_t CMD_FLUSH_RX      = 0xE2;
constexpr uint8_t CMD_NOP           = 0xFF;

constexpr uint8_t STATUS_RX_DR   = (1u << 6);
constexpr uint8_t STATUS_TX_DS   = (1u << 5);
constexpr uint8_t STATUS_MAX_RT  = (1u << 4);
constexpr uint8_t CONFIG_BASE    = 0x0C; // 16-bit crc enabled
constexpr uint8_t CONFIG_PWR_UP  = (1u << 1);
constexpr uint8_t CONFIG_PRIM_RX = (1u << 0);

// nrf24l01+ uses spi mode 0 up to 10 mhz; 8 mhz keeps transfers snappy on the shared bus
const SPISettings kRadioSpi(8000000UL, MSBFIRST, SPI_MODE0);

} // namespace

uint8_t Nrf24Radio::readReg(uint8_t reg) {
  SPI.beginTransaction(kRadioSpi);
  digitalWrite(csnPin_, LOW);
  SPI.transfer(static_cast<uint8_t>(CMD_R_REGISTER | (reg & 0x1Fu)));
  uint8_t v = SPI.transfer(CMD_NOP);
  digitalWrite(csnPin_, HIGH);
  SPI.endTransaction();
  return v;
}

void Nrf24Radio::writeReg(uint8_t reg, uint8_t val) {
  SPI.beginTransaction(kRadioSpi);
  digitalWrite(csnPin_, LOW);
  SPI.transfer(static_cast<uint8_t>(CMD_W_REGISTER | (reg & 0x1Fu)));
  SPI.transfer(val);
  digitalWrite(csnPin_, HIGH);
  SPI.endTransaction();
}

void Nrf24Radio::writeRegBuf(uint8_t reg, const uint8_t* buf, uint8_t len) {
  SPI.beginTransaction(kRadioSpi);
  digitalWrite(csnPin_, LOW);
  SPI.transfer(static_cast<uint8_t>(CMD_W_REGISTER | (reg & 0x1Fu)));
  for (uint8_t i = 0; i < len; ++i) {
    SPI.transfer(buf[i]);
  }
  digitalWrite(csnPin_, HIGH);
  SPI.endTransaction();
}

uint8_t Nrf24Radio::sendCmd(uint8_t cmd) {
  SPI.beginTransaction(kRadioSpi);
  digitalWrite(csnPin_, LOW);
  uint8_t st = SPI.transfer(cmd);
  digitalWrite(csnPin_, HIGH);
  SPI.endTransaction();
  return st;
}

bool Nrf24Radio::initCommon(uint8_t csnPin, uint8_t cePin, uint8_t channel) {
  csnPin_ = csnPin;
  cePin_ = cePin;

  pinMode(csnPin_, OUTPUT);
  pinMode(cePin_, OUTPUT);
  digitalWrite(csnPin_, HIGH);
  digitalWrite(cePin_, LOW);
  delay(5);

  writeReg(REG_CONFIG, CONFIG_BASE);
  writeReg(REG_SETUP_AW, 0x03);    // 5-byte addresses
  writeReg(REG_SETUP_RETR, 0x03);  // 250us retry delay, max 3 retries keeps air time short
  writeReg(REG_RF_CH, static_cast<uint8_t>(channel & 0x7Fu));

  // 2 mbps at -6 dbm base power avoids overloading the gt-24 onboard pa/lna at arm's length
  writeReg(REG_RF_SETUP, 0x0C);

  // read back channel and rf_setup to confirm a real nrf24 is answering on spi
  if (readReg(REG_RF_CH) != (channel & 0x7Fu) || readReg(REG_RF_SETUP) != 0x0C) {
    ok_ = false;
    return false;
  }

  // enable dynamic payload length and piggybacked ack payloads
  writeReg(REG_FEATURE, 0x06);
  writeReg(REG_DYNPD, 0x07); // pipes 0, 1, 2
  writeReg(REG_EN_AA, 0x07); // auto-ack on pipes 0, 1, 2

  sendCmd(CMD_FLUSH_TX);
  sendCmd(CMD_FLUSH_RX);
  writeReg(REG_STATUS, static_cast<uint8_t>(STATUS_RX_DR | STATUS_TX_DS | STATUS_MAX_RT));

  ok_ = true;
  return true;
}

bool Nrf24Radio::beginRx(uint8_t csnPin, uint8_t cePin, uint8_t channel,
                         const uint8_t pipe1Addr[5], uint8_t pipe2Lsb) {
  isRx_ = true;
  if (!initCommon(csnPin, cePin, channel)) return false;

  writeRegBuf(REG_RX_ADDR_P1, pipe1Addr, 5);
  writeReg(REG_RX_ADDR_P2, pipe2Lsb);
  writeReg(REG_EN_RXADDR, 0x06); // enable pipes 1 and 2

  writeReg(REG_CONFIG, static_cast<uint8_t>(CONFIG_BASE | CONFIG_PWR_UP | CONFIG_PRIM_RX));
  delay(2);
  digitalWrite(cePin_, HIGH);
  return true;
}

bool Nrf24Radio::beginTx(uint8_t csnPin, uint8_t cePin, uint8_t channel,
                         const uint8_t txAddr[5]) {
  isRx_ = false;
  if (!initCommon(csnPin, cePin, channel)) return false;

  // pipe 0 must match tx_addr so enhanced shockburst receives auto-ack frames
  writeRegBuf(REG_TX_ADDR, txAddr, 5);
  writeRegBuf(REG_RX_ADDR_P0, txAddr, 5);
  writeReg(REG_EN_RXADDR, 0x01);

  writeReg(REG_CONFIG, static_cast<uint8_t>(CONFIG_BASE | CONFIG_PWR_UP));
  delay(2);
  return true;
}

bool Nrf24Radio::available(uint8_t* pipeOut) {
  if (!ok_) return false;
  uint8_t fifo = readReg(REG_FIFO_STATUS);
  if (fifo & 0x01u) return false; // rx fifo empty

  uint8_t st = sendCmd(CMD_NOP);
  uint8_t pipe = static_cast<uint8_t>((st >> 1) & 0x07u);
  if (pipe > 5) return false;
  if (pipeOut) *pipeOut = pipe;
  return true;
}

uint8_t Nrf24Radio::readPacket(void* dst, uint8_t maxLen) {
  if (!ok_ || !dst || maxLen == 0) return 0;

  SPI.beginTransaction(kRadioSpi);
  digitalWrite(csnPin_, LOW);
  SPI.transfer(CMD_R_RX_PL_WID);
  uint8_t width = SPI.transfer(CMD_NOP);
  digitalWrite(csnPin_, HIGH);
  SPI.endTransaction();

  // nrf24 datasheet requires flushing rx fifo if width reads > 32 bytes
  if (width == 0 || width > 32) {
    sendCmd(CMD_FLUSH_RX);
    writeReg(REG_STATUS, STATUS_RX_DR);
    return 0;
  }

  uint8_t* out = static_cast<uint8_t*>(dst);
  SPI.beginTransaction(kRadioSpi);
  digitalWrite(csnPin_, LOW);
  SPI.transfer(CMD_R_RX_PAYLOAD);
  for (uint8_t i = 0; i < width; ++i) {
    uint8_t b = SPI.transfer(CMD_NOP);
    if (i < maxLen) out[i] = b;
  }
  digitalWrite(csnPin_, HIGH);
  SPI.endTransaction();

  writeReg(REG_STATUS, STATUS_RX_DR);
  return (width < maxLen) ? width : maxLen;
}

void Nrf24Radio::preloadAck(uint8_t pipe, const void* data, uint8_t len) {
  if (!ok_ || !data || len == 0 || len > 32 || pipe > 5) return;

  // flush stale ack payloads if tx fifo is full so sync ticks stay fresh
  if (readReg(REG_FIFO_STATUS) & 0x20u) {
    sendCmd(CMD_FLUSH_TX);
  }

  const uint8_t* src = static_cast<const uint8_t*>(data);
  SPI.beginTransaction(kRadioSpi);
  digitalWrite(csnPin_, LOW);
  SPI.transfer(static_cast<uint8_t>(CMD_W_ACK_PAYLOAD | (pipe & 0x07u)));
  for (uint8_t i = 0; i < len; ++i) {
    SPI.transfer(src[i]);
  }
  digitalWrite(csnPin_, HIGH);
  SPI.endTransaction();
}

bool Nrf24Radio::sendPacket(const void* data, uint8_t len,
                            void* ackOut, uint8_t maxAckLen, uint8_t* ackLenOut) {
  if (ackLenOut) *ackLenOut = 0;
  if (!ok_ || !data || len == 0 || len > 32) return false;

  writeReg(REG_STATUS, static_cast<uint8_t>(STATUS_TX_DS | STATUS_MAX_RT));

  const uint8_t* src = static_cast<const uint8_t*>(data);
  SPI.beginTransaction(kRadioSpi);
  digitalWrite(csnPin_, LOW);
  SPI.transfer(CMD_W_TX_PAYLOAD);
  for (uint8_t i = 0; i < len; ++i) {
    SPI.transfer(src[i]);
  }
  digitalWrite(csnPin_, HIGH);
  SPI.endTransaction();

  // pulse ce > 10us to trigger enhanced shockburst transmission
  digitalWrite(cePin_, HIGH);
  delayMicroseconds(15);
  digitalWrite(cePin_, LOW);

  uint32_t startUs = micros();
  uint8_t st = 0;
  while (micros() - startUs < 4000UL) {
    st = sendCmd(CMD_NOP);
    if (st & (STATUS_TX_DS | STATUS_MAX_RT)) break;
    delayMicroseconds(50);
  }

  if (st & STATUS_TX_DS) {
    writeReg(REG_STATUS, STATUS_TX_DS);
    if ((st & STATUS_RX_DR) && ackOut && maxAckLen > 0) {
      uint8_t n = readPacket(ackOut, maxAckLen);
      if (ackLenOut) *ackLenOut = n;
    } else if (st & STATUS_RX_DR) {
      sendCmd(CMD_FLUSH_RX);
      writeReg(REG_STATUS, STATUS_RX_DR);
    }
    return true;
  }

  sendCmd(CMD_FLUSH_TX);
  writeReg(REG_STATUS, STATUS_MAX_RT);
  return false;
}

void Nrf24Radio::powerDown() {
  if (!ok_) return;
  digitalWrite(cePin_, LOW);
  uint8_t cfg = isRx_ ? static_cast<uint8_t>(CONFIG_BASE | CONFIG_PRIM_RX) : CONFIG_BASE;
  writeReg(REG_CONFIG, cfg);
}

void Nrf24Radio::powerUp() {
  if (!ok_) return;
  uint8_t cfg = isRx_
      ? static_cast<uint8_t>(CONFIG_BASE | CONFIG_PWR_UP | CONFIG_PRIM_RX)
      : static_cast<uint8_t>(CONFIG_BASE | CONFIG_PWR_UP);
  writeReg(REG_CONFIG, cfg);
  delay(2);
  if (isRx_) digitalWrite(cePin_, HIGH);
}
