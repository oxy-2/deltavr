// deltavr headset firmware
// design phase skeleton. it does basically nothing yet, the point is that the
// hmd has firmware on the repo like every other board with an mcu on it.
// not built, not flashed, not tested. dont expect it to run.

#include "../common/pins.h"

// the hmd has the nrf24 radio, the imu and the rgb led.
// no adc, no buttons, no ir leds, those are controller things.

static void headset_init(void)
{
    // TODO: spi up for the radio + imu
    // TODO: nrf24 init (csn, ce, irq)
    // TODO: lsm6dsv init on imu cs
    // TODO: rgb led pins as outputs
}

static void set_led(uint8_t r, uint8_t g, uint8_t b)
{
    // placeholder, real pwm comes later
    (void)r;
    (void)g;
    (void)b;
}

int main(void)
{
    headset_init();
    set_led(0, 0, 0);

    while (1) {
        // TODO: read the imu, talk to the radio, blink something
    }

    return 0;
}
