// deltavr controller firmware (left)
// design phase skeleton. nothing is wired up yet, it's the pin map with
// function names around it. not built, not flashed, not tested.

#include "../common/pins.h"

// the controller has the radio, the imu, the adc, the buttons and the ir leds.
// no rgb status led, that one lives on the hmd.
//
// ads1115 channels:
//   ain0, ain1 -> ss49e hall sensors
//   ain2, ain3 -> ps5 stick x and y

static void controller_init(void)
{
    // TODO: spi up for the radio + imu
    // TODO: radio + imu init
    // TODO: i2c up, ads1115 at 0x48
    // TODO: buttons as inputs with pullups
    // TODO: ir gate pin as output, start low
}

int main(void)
{
    controller_init();

    while (1) {
        // TODO: read the imu
        // TODO: read the adc channels
        // TODO: read the buttons
        // TODO: poke the radio, pulse the ir leds
    }

    return 0;
}
