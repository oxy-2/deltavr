#include "controller_app.h"

#include <Arduino.h>
#include <SPI.h>
#include <Wire.h>
#include <nrf.h>
#include <string.h>

#include "pins.h"

namespace {

constexpr uint32_t TX_PERIOD_US      = 8333UL;  // 120 hz matches the ov9281 camera rate
constexpr uint32_t STROBE_PERIOD_US  = 8333UL;
constexpr uint32_t STROBE_PULSE_US   = 1800UL;  // short pulse keeps tracking blobs sharp during motion
constexpr uint32_t DEBOUNCE_MS       = 12UL;
constexpr uint32_t IDLE_IR_OFF_MS    = 30000UL;  // kill ir leds after 30s without a headset link
constexpr uint32_t IDLE_SLEEP_MS     = 300000UL; // enter system off after 5 min idle on battery

constexpr uint16_t TRIG_ON_THRESH    = 36000u;
constexpr uint16_t TRIG_OFF_THRESH   = 26000u;

constexpr uint8_t kBtnPins[4] = {
  pins::BTN_F1,
  pins::BTN_F2,
  pins::BTN_S1,
  pins::BTN_JOY,
};

void rebootToUf2() {
  __disable_irq();
  NRF_POWER->GPREGRET = 0x57UL;
  __DSB();
  NVIC_SystemReset();
  while (true) {}
}

void disconnectPin(uint8_t pin) {
  NRF_GPIO_Type* port = (pin < 32u) ? NRF_P0 : NRF_P1;
  uint8_t idx = pin & 31u;
  port->PIN_CNF[idx] =
      (GPIO_PIN_CNF_DIR_Input        << GPIO_PIN_CNF_DIR_Pos) |
      (GPIO_PIN_CNF_INPUT_Disconnect << GPIO_PIN_CNF_INPUT_Pos) |
      (GPIO_PIN_CNF_PULL_Disabled    << GPIO_PIN_CNF_PULL_Pos) |
      (GPIO_PIN_CNF_DRIVE_S0S1       << GPIO_PIN_CNF_DRIVE_Pos) |
      (GPIO_PIN_CNF_SENSE_Disabled   << GPIO_PIN_CNF_SENSE_Pos);
}

} // namespace

DeltaController::DeltaController(const ControllerConfig& cfg) : cfg_(cfg) {}

void DeltaController::begin() {
  // enable nice!nano 3.3v ldo and internal dc/dc bucks before talking to external sensors
  pinMode(pins::EXT_VCC, OUTPUT);
  digitalWrite(pins::EXT_VCC, HIGH);
  pinMode(pins::BOARD_LED, OUTPUT);
  digitalWrite(pins::BOARD_LED, LOW);

  NRF_POWER->DCDCEN  = POWER_DCDCEN_DCDCEN_Enabled  << POWER_DCDCEN_DCDCEN_Pos;
  NRF_POWER->DCDCEN0 = POWER_DCDCEN0_DCDCEN_Enabled << POWER_DCDCEN0_DCDCEN_Pos;

  pinMode(pins::IR_GATE, OUTPUT);
  digitalWrite(pins::IR_GATE, LOW);

  for (uint8_t i = 0; i < 4; ++i) {
    pinMode(kBtnPins[i], INPUT_PULLUP);
  }
  pinMode(pins::NRF24_IRQ, INPUT_PULLUP);
  pinMode(pins::IMU_INT1, INPUT);
  pinMode(pins::IMU_INT2, INPUT);

  // let the 3.3v rail settle before probing spi and i2c devices
  delay(40);

  // de-assert both spi chip selects before initializing the shared bus
  pinMode(pins::IMU_CS, OUTPUT);
  digitalWrite(pins::IMU_CS, HIGH);
  pinMode(pins::NRF24_CSN, OUTPUT);
  digitalWrite(pins::NRF24_CSN, HIGH);

  SPI.setPins(pins::SPI_MISO, pins::SPI_SCK, pins::SPI_MOSI);
  SPI.begin();

  Wire.setPins(pins::ADC_SDA, pins::ADC_SCL);
  Wire.begin();
  Wire.setClock(400000UL);

  Serial.begin(115200);

  battery_.begin();
  imu_.begin(pins::IMU_CS);
  radio_.beginTx(pins::NRF24_CSN, pins::NRF24_CE, radio_cfg::RF_CHANNEL, cfg_.txAddress);
  adc_.begin(pins::ADS1115_ADDR);

  if (imu_.isOk()) {
    imu_.calibrateGyro(160);
  }
  if (adc_.isOk()) {
    adc_.calibrateCenter(6);
  }

  fusion_.reset();
  lastImuUs_ = micros();
  lastTxUs_ = lastImuUs_;
  strobeOriginUs_ = lastImuUs_;
  lastActiveMs_ = millis();
}

uint8_t DeltaController::readButtonsDebounced(uint32_t nowMs, uint16_t trigVal, uint16_t gripVal) {
  uint8_t mask = 0;
  for (uint8_t i = 0; i < 4; ++i) {
    uint8_t pressed = (digitalRead(kBtnPins[i]) == LOW) ? 1u : 0u;
    if (pressed != btnRaw_[i]) {
      btnRaw_[i] = pressed;
      btnChangedMs_[i] = nowMs;
    }
    if ((nowMs - btnChangedMs_[i]) >= DEBOUNCE_MS) {
      btnStable_[i] = btnRaw_[i];
    }
    if (btnStable_[i]) {
      mask |= static_cast<uint8_t>(1u << i);
    }
  }

  // hysteresis turns the analog hall triggers into clean digital click bits too
  if (!trigLatch_ && trigVal >= TRIG_ON_THRESH) trigLatch_ = true;
  else if (trigLatch_ && trigVal <= TRIG_OFF_THRESH) trigLatch_ = false;
  if (trigLatch_) mask |= deltavr::BTN_BIT_TRIG;

  if (!gripLatch_ && gripVal >= TRIG_ON_THRESH) gripLatch_ = true;
  else if (gripLatch_ && gripVal <= TRIG_OFF_THRESH) gripLatch_ = false;
  if (gripLatch_) mask |= deltavr::BTN_BIT_GRIP;

  return mask;
}

void DeltaController::updateIrConstellation(uint32_t nowUs, uint32_t nowMs) {
  bool linkAlive = (lastAckMs_ != 0) && ((nowMs - lastAckMs_) < IDLE_IR_OFF_MS);
  bool recentInput = (nowMs - lastActiveMs_) < IDLE_IR_OFF_MS;

  if ((!linkAlive && !recentInput) || irDuty_ == 0) {
    analogWrite(pins::IR_GATE, 0);
    digitalWrite(pins::IR_GATE, LOW);
    return;
  }

  if (irStrobeMode_) {
    uint32_t phase = (nowUs - strobeOriginUs_) % STROBE_PERIOD_US;
    digitalWrite(pins::IR_GATE, (phase < STROBE_PULSE_US) ? HIGH : LOW);
  } else {
    analogWrite(pins::IR_GATE, irDuty_);
  }
}

void DeltaController::enterSystemOff() {
  analogWrite(pins::IR_GATE, 0);
  digitalWrite(pins::IR_GATE, LOW);
  radio_.powerDown();

  SPI.end();
  Wire.end();

  // disconnect bus pins so external chips cannot be back-powered once ext_vcc drops
  disconnectPin(pins::SPI_SCK);
  disconnectPin(pins::SPI_MOSI);
  disconnectPin(pins::SPI_MISO);
  disconnectPin(pins::IMU_CS);
  disconnectPin(pins::NRF24_CSN);
  disconnectPin(pins::NRF24_CE);
  disconnectPin(pins::ADC_SDA);
  disconnectPin(pins::ADC_SCL);

  digitalWrite(pins::EXT_VCC, LOW);
  digitalWrite(pins::BOARD_LED, LOW);

  // arm active-low wake sense on s1 (menu button, p0.11)
  uint32_t waitStart = millis();
  while (digitalRead(pins::BTN_S1) == LOW && (millis() - waitStart < 3000UL)) {
    delay(15);
  }
  NRF_P0->PIN_CNF[pins::BTN_S1] =
      (GPIO_PIN_CNF_DIR_Input     << GPIO_PIN_CNF_DIR_Pos) |
      (GPIO_PIN_CNF_INPUT_Connect << GPIO_PIN_CNF_INPUT_Pos) |
      (GPIO_PIN_CNF_PULL_Pullup   << GPIO_PIN_CNF_PULL_Pos) |
      (GPIO_PIN_CNF_DRIVE_S0S1    << GPIO_PIN_CNF_DRIVE_Pos) |
      (GPIO_PIN_CNF_SENSE_Low     << GPIO_PIN_CNF_SENSE_Pos);
  NRF_P0->LATCH = (1UL << pins::BTN_S1);

  __disable_irq();
  NRF_POWER->SYSTEMOFF = POWER_SYSTEMOFF_SYSTEMOFF_Enter << POWER_SYSTEMOFF_SYSTEMOFF_Pos;
  __DSB();
  while (true) {
    __WFE();
  }
}

void DeltaController::loop() {
  uint32_t nowUs = micros();
  uint32_t nowMs = millis();

  if (battery_.isUsbPresent()) {
    handleSerial(nowMs);
  }

  battery_.poll(nowMs);
  adc_.poll(nowUs);

  if (imu_.isOk() && imu_.dataReady()) {
    ImuSample s;
    if (imu_.readSample(s)) {
      if (cfg_.rotateImu180Z) {
        // proper 180-deg rotation around z keeps the imu coordinate frame right-handed
        s.ax = -s.ax;
        s.ay = -s.ay;
        s.gx = -s.gx;
        s.gy = -s.gy;
      }
      float dt = static_cast<float>(nowUs - lastImuUs_) * 1e-6f;
      lastImuUs_ = nowUs;
      fusion_.update(s, dt);
      lastImu_ = s;
    }
  }

  const ControllerAnalog& analog = adc_.values();
  uint8_t buttons = readButtonsDebounced(nowMs, analog.trigger, analog.grip);
  if (buttons != 0 || analog.trigger > 4000 || analog.grip > 4000) {
    lastActiveMs_ = nowMs;
  }

  // drop into system off on battery if neither the headset nor the user has touched it in 5 min
  bool linkIdle = (lastAckMs_ == 0) ? (nowMs >= IDLE_SLEEP_MS) : ((nowMs - lastAckMs_) >= IDLE_SLEEP_MS);
  if (!battery_.isUsbPresent() && linkIdle && ((nowMs - lastActiveMs_) >= IDLE_SLEEP_MS)) {
    enterSystemOff();
  }

  updateIrConstellation(nowUs, nowMs);

  if (nowUs - lastTxUs_ < TX_PERIOD_US) {
    return;
  }
  lastTxUs_ = nowUs;

  const Quat& q = fusion_.orientation();
  int16_t joyX = cfg_.invertJoyX ? static_cast<int16_t>(-analog.joyX) : analog.joyX;

  deltavr::ControllerPacket pkt = {};
  pkt.magic      = deltavr::CTRL_PKT_MAGIC;
  pkt.side       = static_cast<uint8_t>(cfg_.side);
  pkt.seq        = ++seq_;
  pkt.qw         = deltavr::floatToQ15(q.w);
  pkt.qx         = deltavr::floatToQ15(q.x);
  pkt.qy         = deltavr::floatToQ15(q.y);
  pkt.qz         = deltavr::floatToQ15(q.z);
  pkt.gyroX      = static_cast<int16_t>(lastImu_.gx * 16.0f);
  pkt.gyroY      = static_cast<int16_t>(lastImu_.gy * 16.0f);
  pkt.gyroZ      = static_cast<int16_t>(lastImu_.gz * 16.0f);
  pkt.joyX       = joyX;
  pkt.joyY       = analog.joyY;
  pkt.trigger    = analog.trigger;
  pkt.grip       = analog.grip;
  pkt.buttons    = buttons;
  pkt.batteryPct = battery_.percent();
  pkt.crc16      = deltavr::crc16Ccitt(
      reinterpret_cast<const uint8_t*>(&pkt), sizeof(pkt) - sizeof(pkt.crc16));

  deltavr::AckSyncPacket ack = {};
  uint8_t ackLen = 0;
  bool ok = radio_.sendPacket(&pkt, sizeof(pkt), &ack, sizeof(ack), &ackLen);
  if (ok) {
    ++txOkCount_;
    lastAckMs_ = nowMs;
    if (ackLen == sizeof(ack) &&
        ack.magic == deltavr::ACK_PKT_MAGIC &&
        ack.checksum == deltavr::ackChecksum(ack)) {
      irDuty_ = ack.irDuty;
      irStrobeMode_ = (ack.flags & deltavr::ACK_FLAG_STROBE) != 0;
      strobeOriginUs_ = nowUs;
      if (ack.flags & deltavr::ACK_FLAG_RECAL) {
        imu_.calibrateGyro(160);
        fusion_.reset();
      }
    }
  } else {
    ++txFailCount_;
  }
}

void DeltaController::handleSerial(uint32_t nowMs) {
  (void)nowMs;
  while (Serial.available()) {
    char c = static_cast<char>(Serial.read());
    if (c == '\r' || c == '\n') {
      if (cmdLen_ == 0) continue;
      cmdBuf_[cmdLen_] = '\0';
      cmdLen_ = 0;

      if (strcmp(cmdBuf_, "status") == 0 || strcmp(cmdBuf_, "?") == 0) {
        printStatus();
      } else if (strcmp(cmdBuf_, "cal") == 0) {
        imu_.calibrateGyro(160);
        adc_.calibrateCenter(6);
        fusion_.reset();
        Serial.println("ok cal");
      } else if (strncmp(cmdBuf_, "ir ", 3) == 0) {
        long v = strtol(cmdBuf_ + 3, nullptr, 10);
        if (v < 0) v = 0;
        if (v > 255) v = 255;
        irDuty_ = static_cast<uint8_t>(v);
        irStrobeMode_ = false;
        lastActiveMs_ = millis();
        Serial.println("ok ir");
      } else if (strcmp(cmdBuf_, "boot") == 0) {
        Serial.println("entering uf2...");
        Serial.flush();
        delay(40);
        rebootToUf2();
      } else {
        Serial.println("cmds: status, cal, ir <0-255>, boot");
      }
    } else if (static_cast<size_t>(cmdLen_) + 1u < sizeof(cmdBuf_)) {
      cmdBuf_[cmdLen_++] = c;
    }
  }
}

void DeltaController::printStatus() {
  const ControllerAnalog& a = adc_.values();
  const Quat& q = fusion_.orientation();
  Serial.print("CTRL side=");
  Serial.print(cfg_.side == deltavr::SIDE_LEFT ? "left" : "right");
  Serial.print(" imu=");
  Serial.print(imu_.isOk() ? "ok" : "err");
  Serial.print("(0x");
  Serial.print(imu_.whoAmI(), HEX);
  Serial.print(") rf=");
  Serial.print(radio_.isOk() ? "ok" : "err");
  Serial.print(" adc=");
  Serial.print(adc_.isOk() ? "ok" : "err");
  Serial.print(" tx=");
  Serial.print(txOkCount_);
  Serial.print("/");
  Serial.print(txFailCount_);
  Serial.print(" joy=");
  Serial.print(a.joyX);
  Serial.print(",");
  Serial.print(a.joyY);
  Serial.print(" hall=");
  Serial.print(a.trigger);
  Serial.print(",");
  Serial.print(a.grip);
  Serial.print(" q=");
  Serial.print(q.w, 3);
  Serial.print(",");
  Serial.print(q.x, 3);
  Serial.print(",");
  Serial.print(q.y, 3);
  Serial.print(",");
  Serial.print(q.z, 3);
  Serial.print(" bat=");
  Serial.print(battery_.percent());
  Serial.println("%");
}
