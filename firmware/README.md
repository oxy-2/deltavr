# deltavr firmware

firmware for the deltavr headset and both controllers. all three boards run a nice!nano (nRF52840), so i put the shared drivers, pin map, and radio structs into `common/` instead of copy-pasting the same code into three folders.

everything here compiles with `adafruit:nrf52:pca10056` (`--warnings all`, zero warnings) straight into drag-and-drop `.uf2` files. none of it has been flashed to a real deltavr pcb yet since the boards arent built yet, so treat this as the first real bring-up firmware ready for when they land.

## layout

| folder              | use                                                                                                                             |
| ------------------- | ------------------------------------------------------------------------------------------------------------------------------- |
| `common/`           | shared library (`lsm6dsv`, `imu_fusion`, `nrf24`, `ads1115`, `battery`, `pins.h`, `protocol.h`) plus the shared controller loop |
| `headset/`          | hmd sketch: imu fusion, nrf24 receiver for left + right, ack sync payloads, rgb status led, and 120 hz usb telemetry            |
| `controller-left/`  | left controller wrapper using `ADDR_LEFT` and native pcb axes                                                                   |
| `controller-right/` | right controller wrapper using `ADDR_RIGHT` with flipped stick x and a 180-deg z imu rotation for the mirrored pcb              |
| `build.ps1`         | builds all three with `arduino-cli` and spits out `.uf2` files into `build/`                                                    |
| `releases/`         | prebuilt `.uf2` binaries for all three boards (`headset`, `controller-left`, `controller-right`)                                |

## pin map

pulled straight from the kicad boards in `kicad/`, `kicad controller L/`, and `kicad controller R/`.

| function | pin | boards | notes |
|---|---|---|---|
| spi sck / mosi / miso | `P1.15` / `P1.13` / `P0.29` | all | shared between the GT-24 nRF24L01+ and LSM6DSV16XTR |
| nrf24 csn / ce / irq | `P1.11` / `P1.07` / `P1.06` | all | 2 mbps esb on channel 76 (2476 mhz) |
| imu cs / int1 / int2 | `P0.02` / `P1.01` / `P1.02` | all | LSM6DSV16XTR (`WHO_AM_I = 0x70`) |
| rgb status led (r / g / b) | `P1.00` / `P0.24` / `P0.22` | headset | 5mm ragb led, common on gnd via 1k resistors |
| ads1115 sda / scl | `P0.17` / `P0.20` | controllers | i2c `0x48` (`AIN0/1` SS49E hall triggers, `AIN2/3` tmr stick x/y) |
| buttons f1 / f2 / s1 / joy | `P0.24` / `P1.00` / `P0.11` / `P0.22` | controllers | active low to gnd, internal pull-ups |
| ir constellation gate | `P0.31` | controllers | IRLZ44N low-side gate driving the 4x 850nm leds |
| 3.3v ldo enable (`EXT_VCC`) | `P0.13` | all | held high on boot so the external sensors stay powered |

## why things are written the way they are

**imu + fusion (`lsm6dsv`, `imu_fusion`)**:
both the hmd and controllers run the LSM6DSV16XTR over 8 mhz spi at 240 hz (+/-8g, +/-2000 dps) and burst-read all 12 bytes at once with `BDU` on so high/low bytes cant tear mid-read. i went with a lightweight mahony filter here cuz it runs fast in float on the cortex-m4f without eating ram, and it pauses gravity correction during hard swings so fast hand motion doesnt pull the horizon. gyro bias zeros itself on boot (or whenever you send `cal`).

**radio link (`nrf24`, `protocol.h`)**: 
controllers send a packed 30-byte `ControllerPacket` (scaled quaternion, gyro rates, stick, triggers, buttons, battery %, crc-16) at 120 hz to match the OV9281 camera rate. i put esb on channel 76 (above normal wi-fi) and backed base tx power down to `-6 dBm` cuz the GT-24 already has an onboard pa/lna and full power at arms length just saturates the receiver. the headset listens on pipes 1 and 2 and tucks a 6-byte `AckSyncPacket` into every auto-ack so both controllers get ir brightness, strobe sync ticks, and remote recalibration flags for free without another radio round-trip.

**analog inputs + battery (`ads1115`, `battery`)**: 
the ADS1115 runs a non-blocking 860 sps round-robin across `AIN0..AIN3` so i2c never stalls the 240 hz imu loop. resting stick center and SS49E baselines auto-calibrate on boot, and the hall math uses `abs(delta)` so it still works whichever pole of the magnet faces the sensor. battery % is read internally off the nRF52840 `VDDHDIV5` saadc channel with a lipo curve, no external divider needed.

**ir leds + sleep (`controller_app`)**: 
`P0.31` drives the IRLZ44N either with steady pwm or 1.8 ms 120 hz strobes locked to the headset ack tick. if a controller loses the headset link and sits untouched for 30 seconds it kills the ir leds, and after 5 minutes on battery it powers down the nrf24, disconnects the spi/i2c pins so nothing back-powers, drops `EXT_VCC`, and goes into nRF52840 system off (press `S1` to wake it back up).

**headset usb + status led (`headset.ino`)**: kept `UsbTelemetryFrame` at 64 bytes (`0xAA 0x55` sync + timestamp + hmd quat/gyro + both controllers + crc-16) so it fits in a single full-speed usb packet without splitting. send `stream 1` over 115200 serial to turn on binary streaming, or use the text commands (`status`, `stream 0`, `cal`, `ir <0-255>`, `strobe 0|1`, `boot`) when bench testing. the rgb led shows link state at a glance: solid green = both controllers linked, cyan = one linked, slow blue pulse = waiting, blinking red = imu or nrf24 didnt answer.

## building and flashing

needs `arduino-cli` (or arduino ide) with the `adafruit:nrf52` core (`adafruit:nrf52:pca10056`).

```powershell
cd firmware
.\build.ps1
```

or just one board:

```powershell
.\build.ps1 -Target headset
.\build.ps1 -Target controller-left
.\build.ps1 -Target controller-right
```

`.uf2` outputs land in `firmware/build/<target>/<target>.uf2` (prebuilt copies from the latest zero-warning build are also in `firmware/releases/`). double-tap reset on the nice!nano (or send `boot` over usb serial) and drag the matching `.uf2` onto `NICENANO`.
