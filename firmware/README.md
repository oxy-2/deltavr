# deltavr firmware

design phase skeleton for the headset and both controllers. all three run the
same nice!nano (nrf52840), so the pin map lives in `common/pins.h` and each
device folder keeps only the stuff that board actually has.

fair warning: this is not built, not flashed and not tested. it exists so the
firmware side of the project is on the repo while the boards are still being
designed. ari said basic and untested is fine, so this is exactly that.

## whats in here

| folder | device | bits it uses |
|---|---|---|
| `common/` | shared | the pin map, one file |
| `headset/` | hmd | nrf24l01, lsm6dsv imu, rgb status led |
| `controller-left/` | left controller | nrf24l01, lsm6dsv, ads1115, buttons, ir leds |
| `controller-right/` | right controller | same as left |

left and right are the same pcb flipped, so for now their firmware is literally
the same file. when they start to differ (handedness, button mix, whatever)
this is where that happens.

## pins

all of it lives in `common/pins.h`, pulled from the kicad netlists. if a trace
moves on a board, update that file first and everything else follows.

## for actual boards

the nice!nano ships with the adafruit uf2 bootloader, so flashing is: double
tap reset, drag a `.uf2` onto the drive. the build side is still open. zephyr
is the plan since vsd already spits that out.
