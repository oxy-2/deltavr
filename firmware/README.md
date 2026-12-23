# deltavr firmware

firmware for the deltavr headset and both controllers. all three boards run a nice!nano (nrf52840) and share one driver library under `common/` so pin maps, radio packets, and sensor code stay in sync.

all three targets compile cleanly with `adafruit:nrf52:pca10056` (`--warnings all`) into drag-and-drop `.uf2` images. hardware bench testing will happen once the prototype boards are assembled.

## layout

| path | role |
|---|---|
| `common/` | shared drivers (`lsm6dsv`, `imu_fusion`, `nrf24`, `ads1115`, `battery`), `pins.h`, `protocol.h`, and shared controller runtime |
| `headset/` | hmd imu fusion, nrf24 receiver on pipes 1 and 2, ir sync ack payloads, rgb status led, and 120 hz usb telemetry |
| `controller-left/` | left controller entry point on `ADDR_LEFT` with native pcb axes |
| `controller-right/` | right controller entry point on `ADDR_RIGHT` with flipped stick x and 180-deg z imu rotation for the mirrored right pcb |
| `build.ps1` | builds all three targets with `arduino-cli` and converts them to `.uf2` files in `build/` |

## pin map

all pin numbers come from the kicad boards in `kicad/`, `kicad controller L/`, and `kicad controller R/`.

| bus / function | pin | boards | notes |
|---|---|---|---|
| spi sck / mosi / miso | `P1.15` / `P1.13` / `P0.29` | all | shared by gt-24 nrf24l01+ and lsm6dsv16xtr |
| nrf24 csn / ce / irq | `P1.11` / `P1.07` / `P1.06` | all | 2 mbps esb, channel 76 (2476 mhz) |
| imu cs / int1 / int2 | `P0.02` / `P1.01` / `P1.02` | all | lsm6dsv16xtr (`WHO_AM_I = 0x70`) |
| rgb status led (r / g / b) | `P1.00` / `P0.24` / `P0.22` | headset | 5mm ragb with common pin on gnd via 1k resistors |
| ads1115 sda / scl | `P0.17` / `P0.20` | controllers | i2c address `0x48` (`AIN0/1` ss49e triggers, `AIN2/3` tmr stick x/y) |
| buttons f1 / f2 / s1 / joy | `P0.24` / `P1.00` / `P0.11` / `P0.22` | controllers | active low to gnd with internal pull-ups |
| ir constellation gate | `P0.31` | controllers | irlz44n low-side gate driving 4x 850nm tracking leds |
| nice!nano 3.3v ldo enable | `P0.13` | all | kept high on boot so external sensors stay powered |

## how the pieces talk

1. **imu + orientation**: each board samples its lsm6dsv16xtr at 240 hz (+/-8g, +/-2000 dps) over 8 mhz spi and feeds a mahony 6-dof complementary filter. stationary gyro bias is calibrated on boot (or on demand with `cal`).
2. **controller inputs**: both controllers run a non-blocking 860 sps round-robin read on the ads1115 (`AIN0..AIN3`), auto-center the ginfull tmr stick and ss49e hall baselines at startup, apply deadzones, and debounce the four switches.
3. **wireless link (esb)**: controllers transmit a 30-byte `ControllerPacket` (scaled quaternion, gyro rates, stick, triggers, buttons, battery percent, crc-16) at 120 hz over the gt-24 nrf24l01+. the headset listens on pipes 1 and 2 and piggybacks a 6-byte `AckSyncPacket` inside every auto-ack with the current frame tick, ir brightness duty, strobe flag, and optional remote recalibration request.
4. **ir constellation + sleep**: controllers drive `IR_GATE` (`P0.31`) either with pwm or 120 hz strobe pulses aligned to the headset ack tick, shut the ir leds off after 30 seconds without a link or input, and drop into nrf52840 system off (`EXT_VCC` off) after 5 minutes idle on battery (press `S1` to wake).
5. **usb host link**: the headset outputs a 64-byte `UsbTelemetryFrame` (`0xAA 0x55` sync header + hmd quat/gyro + left and right controller states + crc-16) over usb cdc at 120 hz when binary streaming is enabled (`stream 1`), or accepts plain text commands over 115200 baud serial:
   - `status` (or `?`): print imu, radio, controller link counts, and quaternion
   - `stream 1` / `stream 0`: toggle binary usb telemetry output
   - `cal`: recalibrate headset gyro bias and flag both controllers to recalibrate on their next ack
   - `ir <0-255>`: set controller ir constellation duty
   - `strobe 1` / `strobe 0`: toggle exposure-synced ir strobing vs steady pwm
   - `boot`: reboot into the adafruit uf2 bootloader

## status led (headset)

- solid green: imu ok, both controllers linked
- cyan: imu ok, one controller linked
- slow blue pulse: imu ok, waiting for controllers
- blinking red: imu or nrf24 failed init

## building and flashing

requires `arduino-cli` (or arduino ide) with the `adafruit:nrf52` board package (`adafruit:nrf52:pca10056`).

```powershell
cd firmware
.\build.ps1
```

to build a single board:

```powershell
.\build.ps1 -Target headset
.\build.ps1 -Target controller-left
.\build.ps1 -Target controller-right
```

outputs land in `firmware/build/<target>/<target>.uf2`. double-tap reset on the nice!nano (or send `boot` over usb serial) and drag the matching `.uf2` onto the `NICENANO` drive.
