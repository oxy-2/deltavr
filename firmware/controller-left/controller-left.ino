// deltavr left controller firmware (nice!nano nrf52840)
// runs the shared controller stack on the left esb address with native pcb axis orientation.

#include "controller_app.h"
#include "pins.h"

namespace {

const ControllerConfig kLeftConfig = {
  deltavr::SIDE_LEFT,
  radio_cfg::ADDR_LEFT,
  false, // native stick x polarity
  false, // native imu mounting orientation
};

DeltaController g_controller(kLeftConfig);

} // namespace

void setup() {
  g_controller.begin();
}

void loop() {
  g_controller.loop();
}
