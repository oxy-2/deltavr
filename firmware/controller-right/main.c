// deltavr controller firmware (right)
// same board as the left one, just flipped, so this file is a copy on
// purpose. when the two sides start to differ, this is where it happens.
// design phase skeleton, not built, not flashed, not tested.

#include "../common/pins.h"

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
