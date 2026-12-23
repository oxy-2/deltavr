// deltavr headset firmware (nice!nano nrf52840)
// reads the hmd lsm6dsv16x imu, receives left/right controller esb packets over
// the gt-24 nrf24l01+, piggybacks ir constellation sync ticks in ack payloads,
// drives the rgb status led, and streams framed telemetry over usb serial.

#include <Arduino.h>
#include <SPI.h>
#include <nrf.h>
#include <string.h>

#include "imu_fusion.h"
#include "lsm6dsv.h"
#include "nrf24.h"
#include "pins.h"
#include "protocol.h"

namespace {

constexpr uint32_t USB_FRAME_PERIOD_US = 8333UL; // 120 hz matches camera + controller cadence
constexpr uint32_t CTRL_TIMEOUT_MS     = 250UL;

Lsm6dsv    g_imu;
ImuFusion  g_fusion;
Nrf24Radio g_radio;

ImuSample g_lastImu = {};
uint32_t  g_lastImuUs = 0;
uint32_t  g_lastUsbUs = 0;
uint16_t  g_frameTick = 0;

struct PeerTrack {
  deltavr::UsbControllerState state = {};
  uint32_t lastSeenMs = 0;
  uint32_t rxCount = 0;
};

PeerTrack g_peers[2];
uint8_t   g_irDuty = 160;
bool      g_irStrobe = false;
bool      g_pendingRecal[2] = { false, false };
bool      g_binaryStream = false;
uint32_t  g_badCrcCount = 0;

char    g_cmdBuf[64] = {};
uint8_t g_cmdLen = 0;

void rebootToUf2() {
  __disable_irq();
  NRF_POWER->GPREGRET = 0x57UL;
  __DSB();
  NVIC_SystemReset();
  while (true) {}
}

void setStatusLed(uint8_t r, uint8_t g, uint8_t b) {
  analogWrite(pins::HMD_LED_R, r);
  analogWrite(pins::HMD_LED_G, g);
  analogWrite(pins::HMD_LED_B, b);
}

void queueAckForPipe(uint8_t pipe, uint8_t sideIdx) {
  deltavr::AckSyncPacket ack = {};
  ack.magic     = deltavr::ACK_PKT_MAGIC;
  ack.irDuty    = g_irDuty;
  ack.frameTick = g_frameTick;
  ack.flags     = g_irStrobe ? deltavr::ACK_FLAG_STROBE : 0u;
  if (g_pendingRecal[sideIdx]) {
    ack.flags |= deltavr::ACK_FLAG_RECAL;
    g_pendingRecal[sideIdx] = false;
  }
  ack.checksum = deltavr::ackChecksum(ack);
  g_radio.preloadAck(pipe, &ack, sizeof(ack));
}

void pollRadio(uint32_t nowMs) {
  if (!g_radio.isOk()) return;

  uint8_t pipe = 0;
  while (g_radio.available(&pipe)) {
    deltavr::ControllerPacket pkt = {};
    uint8_t n = g_radio.readPacket(&pkt, sizeof(pkt));
    if (n != sizeof(pkt) || pkt.magic != deltavr::CTRL_PKT_MAGIC) {
      continue;
    }

    uint16_t expectCrc = deltavr::crc16Ccitt(
        reinterpret_cast<const uint8_t*>(&pkt), sizeof(pkt) - sizeof(pkt.crc16));
    if (expectCrc != pkt.crc16) {
      ++g_badCrcCount;
      continue;
    }

    uint8_t idx = (pkt.side == deltavr::SIDE_RIGHT) ? 1u : 0u;
    PeerTrack& peer = g_peers[idx];
    peer.lastSeenMs        = nowMs;
    peer.rxCount          += 1;
    peer.state.connected   = 1;
    peer.state.buttons     = pkt.buttons;
    peer.state.batteryPct  = pkt.batteryPct;
    peer.state.qw          = pkt.qw;
    peer.state.qx          = pkt.qx;
    peer.state.qy          = pkt.qy;
    peer.state.qz          = pkt.qz;
    peer.state.joyX        = pkt.joyX;
    peer.state.joyY        = pkt.joyY;
    peer.state.trigger     = pkt.trigger;
    peer.state.grip        = pkt.grip;

    // reload next ack payload immediately so the following packet carries an up-to-date sync tick
    queueAckForPipe(pipe, idx);
  }

  for (uint8_t i = 0; i < 2; ++i) {
    if (g_peers[i].state.connected && (nowMs - g_peers[i].lastSeenMs > CTRL_TIMEOUT_MS)) {
      g_peers[i].state.connected = 0;
    }
  }
}

void updateLed(uint32_t nowMs) {
  if (!g_imu.isOk() || !g_radio.isOk()) {
    bool on = ((nowMs / 300UL) & 1UL) != 0;
    setStatusLed(on ? 180 : 0, 0, 0);
    return;
  }

  bool hasL = g_peers[0].state.connected != 0;
  bool hasR = g_peers[1].state.connected != 0;

  if (hasL && hasR) {
    setStatusLed(0, 140, 0);
  } else if (hasL || hasR) {
    setStatusLed(0, 100, 120);
  } else {
    // soft blue pulse while waiting for controllers to link
    uint32_t ph = (nowMs / 12UL) & 255UL;
    uint8_t b = (ph < 128UL) ? static_cast<uint8_t>(ph) : static_cast<uint8_t>(255UL - ph);
    setStatusLed(0, 0, static_cast<uint8_t>(24u + b));
  }
}

void sendUsbFrame(uint32_t nowUs) {
  if (!g_binaryStream || !Serial) return;

  const Quat& q = g_fusion.orientation();
  deltavr::UsbTelemetryFrame frame = {};
  frame.sync0       = deltavr::USB_SYNC_0;
  frame.sync1       = deltavr::USB_SYNC_1;
  frame.version     = 1;
  frame.flags       = (g_imu.isOk() ? 1u : 0u) | (g_radio.isOk() ? 2u : 0u);
  frame.timestampUs = nowUs;
  frame.hmdQw       = deltavr::floatToQ15(q.w);
  frame.hmdQx       = deltavr::floatToQ15(q.x);
  frame.hmdQy       = deltavr::floatToQ15(q.y);
  frame.hmdQz       = deltavr::floatToQ15(q.z);
  frame.hmdGyroX    = static_cast<int16_t>(g_lastImu.gx * 16.0f);
  frame.hmdGyroY    = static_cast<int16_t>(g_lastImu.gy * 16.0f);
  frame.hmdGyroZ    = static_cast<int16_t>(g_lastImu.gz * 16.0f);
  frame.left        = g_peers[0].state;
  frame.right       = g_peers[1].state;
  frame.crc16       = deltavr::crc16Ccitt(
      reinterpret_cast<const uint8_t*>(&frame), sizeof(frame) - sizeof(frame.crc16));

  Serial.write(reinterpret_cast<const uint8_t*>(&frame), sizeof(frame));
}

void printStatus() {
  const Quat& q = g_fusion.orientation();
  Serial.print("HMD imu=");
  Serial.print(g_imu.isOk() ? "ok" : "err");
  Serial.print("(0x");
  Serial.print(g_imu.whoAmI(), HEX);
  Serial.print(") rf=");
  Serial.print(g_radio.isOk() ? "ok" : "err");
  Serial.print(" L=");
  Serial.print(g_peers[0].state.connected ? "on" : "off");
  Serial.print("(");
  Serial.print(g_peers[0].rxCount);
  Serial.print(") R=");
  Serial.print(g_peers[1].state.connected ? "on" : "off");
  Serial.print("(");
  Serial.print(g_peers[1].rxCount);
  Serial.print(") badcrc=");
  Serial.print(g_badCrcCount);
  Serial.print(" ir=");
  Serial.print(g_irDuty);
  Serial.print(g_irStrobe ? " strobe" : " pwm");
  Serial.print(" q=");
  Serial.print(q.w, 3);
  Serial.print(",");
  Serial.print(q.x, 3);
  Serial.print(",");
  Serial.print(q.y, 3);
  Serial.print(",");
  Serial.println(q.z, 3);
}

void handleSerial() {
  while (Serial.available()) {
    char c = static_cast<char>(Serial.read());
    if (c == '\r' || c == '\n') {
      if (g_cmdLen == 0) continue;
      g_cmdBuf[g_cmdLen] = '\0';
      g_cmdLen = 0;

      if (strcmp(g_cmdBuf, "status") == 0 || strcmp(g_cmdBuf, "?") == 0) {
        g_binaryStream = false;
        printStatus();
      } else if (strcmp(g_cmdBuf, "stream 1") == 0) {
        g_binaryStream = true;
      } else if (strcmp(g_cmdBuf, "stream 0") == 0) {
        g_binaryStream = false;
        Serial.println("ok stream off");
      } else if (strcmp(g_cmdBuf, "cal") == 0) {
        g_imu.calibrateGyro(200);
        g_fusion.reset();
        g_pendingRecal[0] = true;
        g_pendingRecal[1] = true;
        Serial.println("ok cal");
      } else if (strncmp(g_cmdBuf, "ir ", 3) == 0) {
        long v = strtol(g_cmdBuf + 3, nullptr, 10);
        if (v < 0) v = 0;
        if (v > 255) v = 255;
        g_irDuty = static_cast<uint8_t>(v);
        Serial.println("ok ir");
      } else if (strcmp(g_cmdBuf, "strobe 1") == 0) {
        g_irStrobe = true;
        Serial.println("ok strobe on");
      } else if (strcmp(g_cmdBuf, "strobe 0") == 0) {
        g_irStrobe = false;
        Serial.println("ok strobe off");
      } else if (strcmp(g_cmdBuf, "boot") == 0) {
        Serial.println("entering uf2...");
        Serial.flush();
        delay(40);
        rebootToUf2();
      } else {
        Serial.println("cmds: status, stream 0|1, cal, ir <0-255>, strobe 0|1, boot");
      }
    } else if (static_cast<size_t>(g_cmdLen) + 1u < sizeof(g_cmdBuf)) {
      g_cmdBuf[g_cmdLen++] = c;
    }
  }
}

} // namespace

void setup() {
  pinMode(pins::EXT_VCC, OUTPUT);
  digitalWrite(pins::EXT_VCC, HIGH);
  pinMode(pins::BOARD_LED, OUTPUT);
  digitalWrite(pins::BOARD_LED, LOW);

  NRF_POWER->DCDCEN  = POWER_DCDCEN_DCDCEN_Enabled  << POWER_DCDCEN_DCDCEN_Pos;
  NRF_POWER->DCDCEN0 = POWER_DCDCEN0_DCDCEN_Enabled << POWER_DCDCEN0_DCDCEN_Pos;

  pinMode(pins::HMD_LED_R, OUTPUT);
  pinMode(pins::HMD_LED_G, OUTPUT);
  pinMode(pins::HMD_LED_B, OUTPUT);
  setStatusLed(0, 0, 60);

  pinMode(pins::NRF24_IRQ, INPUT_PULLUP);
  pinMode(pins::IMU_INT1, INPUT);
  pinMode(pins::IMU_INT2, INPUT);

  delay(40);

  pinMode(pins::IMU_CS, OUTPUT);
  digitalWrite(pins::IMU_CS, HIGH);
  pinMode(pins::NRF24_CSN, OUTPUT);
  digitalWrite(pins::NRF24_CSN, HIGH);

  SPI.setPins(pins::SPI_MISO, pins::SPI_SCK, pins::SPI_MOSI);
  SPI.begin();

  Serial.begin(115200);

  g_imu.begin(pins::IMU_CS);
  if (g_imu.isOk()) {
    g_imu.calibrateGyro(200);
  }
  g_fusion.reset();

  g_radio.beginRx(pins::NRF24_CSN, pins::NRF24_CE, radio_cfg::RF_CHANNEL,
                  radio_cfg::ADDR_LEFT, radio_cfg::ADDR_RIGHT[0]);
  if (g_radio.isOk()) {
    queueAckForPipe(1, 0);
    queueAckForPipe(2, 1);
  }

  g_lastImuUs = micros();
  g_lastUsbUs = g_lastImuUs;
}

void loop() {
  uint32_t nowUs = micros();
  uint32_t nowMs = millis();

  handleSerial();
  pollRadio(nowMs);

  if (g_imu.isOk() && g_imu.dataReady()) {
    ImuSample s;
    if (g_imu.readSample(s)) {
      float dt = static_cast<float>(nowUs - g_lastImuUs) * 1e-6f;
      g_lastImuUs = nowUs;
      g_fusion.update(s, dt);
      g_lastImu = s;
    }
  }

  updateLed(nowMs);

  if (nowUs - g_lastUsbUs >= USB_FRAME_PERIOD_US) {
    g_lastUsbUs = nowUs;
    ++g_frameTick;
    sendUsbFrame(nowUs);
  }
}
