// deltavr right controller firmware (nice!nano nrf52840)
// runs the shared controller stack on the right esb address with mirrored stick and imu axes.

#include "controller_app.h"
#include "pins.h"

namespace {

const ControllerConfig kRightConfig = {
  deltavr::SIDE_RIGHT,
  radio_cfg::ADDR_RIGHT,
  true,  // mirrored right controller pcb flips horizontal stick axis
  true,  // 180-deg z rotation keeps right-handed imu frame on the flipped pcb
};

DeltaController g_controller(kRightConfig);

} // namespace

void setup() {
  g_controller.begin();
}

void loop() {
  g_controller.loop();
}
