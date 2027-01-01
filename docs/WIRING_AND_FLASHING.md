# EH3D-NODE-PNP-FEEDER: wiring and flashing guide

**English** · [Español](WIRING_AND_FLASHING_spa.md) · [Deutsch](WIRING_AND_FLASHING_deu.md) · [Français](WIRING_AND_FLASHING_fra.md) · [Italiano](WIRING_AND_FLASHING_ita.md) · [日本語](WIRING_AND_FLASHING_jpn.md) · [中文](WIRING_AND_FLASHING_zho.md) · [Português](WIRING_AND_FLASHING_por.md)

[User manual](USER_MANUAL.md)

> **Nothing described here has been tried on a board, a module or a machine.** Everything comes from the source code, its settings and the published files. Check every pin against the schematic of your board and with a meter, take the tool out and keep a hand on the mains switch. None of this is a safety system.

The logic of the node for the tape feeders of a pick and place machine.

## 1. What you need

- A computer with a C++17 compiler and CMake 3.16 or newer. No hardware.

## 2. Board and power

**The firmware of this node carries the panel, the network, the Wi-Fi set-up over USB, the signed update and the machine part ([FIRMWARE.md](FIRMWARE.md)). The machine part is off until it is switched on, drives only the pins that are named, and has never run on a board.** The board is proposed (ESP32-S3-WROOM-1 N16R8, or Waveshare ESP32-S3-ETH with cable); drivers, motors, sensors and power supply are not chosen.

## 3. Wiring: inputs and outputs

What follows is the preliminary shape of the hardware ([HARDWARE.md](HARDWARE.md)), not a wiring diagram:

| `bus` | Notes |
|---|---|
| rs485 | one twisted pair, half duplex, transceiver with DE/RE, termination at both ends |
| can | one twisted pair, transceiver, termination at both ends |
| i2c | clock and data with pull-ups, short distances |

Up to 32 feeders. With `auto_address` one more line goes from feeder to feeder; its pin and levels are not decided.

**Proposed pins, not verified on any board.** They are free on both board profiles when no camera or SD card is used. The firmware configures none of them by default: each is a setting of the machine part.

| Signal | GPIO |
|---|---|
| RS-485 TX / RX / DE-RE | 17 / 18 / 16 |
| CAN TX / RX | 15 / 21 |
| I2C SDA / SCL | 1 / 2 |
| Addressing line (`auto_address`) | 47 |
| Stop button (`stop_pin`) | 38 |

**Proposed pins of a feeder (`role = feeder`), not verified on any board.** All of them must be named before the machine part drives anything; the stall line (`pin_motor_diag`) is required with a stepper.

| Signal | GPIO |
|---|---|
| Step (`pin_step`) | 5 |
| Direction (`pin_dir`) | 6 |
| Driver enable (`pin_motor_enable`) | 7 |
| Stall line of the driver (`pin_motor_diag`) | 8 |
| Serial line to the driver (optional) (`pin_uart_tx`) | 39 |
| Tension sensor (GPIO 1 to 10) (`pin_tension`) | 4 |
| Tape sensor (`pin_tape`) | 40 |
| Pocket sensor (`pin_pocket`) | 41 |
| Cover film sensor (`pin_film`) | 42 |
| Identify LED (optional) (`pin_led`) | — |
| Addressing in / out (`auto_address`) (`pin_chain_in` / `pin_chain_out`) | — |
| Servo signal (instead of the step motor) (`pin_servo`) | = `pin_step` |

## 4. Physical stop

- **Optional stop button, off by default.** `stop_input = nc` and `stop_pin = <GPIO>` (`off` and `-1` out of the box). Wire a normally closed (NC) contact between that pin and GND; the pin needs a pull-up (3.3 V). Closed loop: the node works. Button pressed, broken wire or unplugged connector: the node stops.
- A trip sends a stop to every feeder at once, stops the heartbeat (the feeders then hold their safe state), refuses every move and is latched. Releasing the button clears nothing: close the loop for `stop_release_ms` (50) and send `POST /api/feeder/ack` with the token.
- With `stop_input = nc` and no pin, the node stays stopped. **Never tried on a board**; the firmware reads the pin only with the machine part switched on; only the simulator has run it. The bench test is F-18 of [HARDWARE.md](HARDWARE.md).
- In a real machine the hardware emergency stop must cut motors, pump and drives by itself.

## 5. Flashing

The releases of this repository from 0.0.9 on hold firmware images. **They are experimental: never tried on a board.** Download `eh3d-node-pnp-feeder-<version>-s3-eth-complete.bin` and `eh3d-node-pnp-feeder-<version>-s3-eth-complete.bin.sha256` into one folder from the latest release (`s3-wifi` for the Wi-Fi board).

Check the download in PowerShell. The two values must be equal; if not, do not use the file.

```powershell
(Get-FileHash .\eh3d-node-pnp-feeder-*-s3-eth-complete.bin -Algorithm SHA256).Hash.ToLower()
Get-Content .\eh3d-node-pnp-feeder-*-s3-eth-complete.bin.sha256
```

Connect the board with a USB data cable and write the image at address `0x0` (`COM5` is an example). This **overwrites the stored settings and users**. The `-app.bin` file is only for the firmware update of the panel, once the node runs.

```powershell
py -m pip install esptool
py -m esptool --chip esp32s3 -p COM5 write_flash 0x0 (Get-Item .\eh3d-node-pnp-feeder-*-s3-eth-complete.bin).FullName
```

### Images with no board mark, and recovery by cable

The panel update refuses every image that does not name its board (`wrong_firmware`). The images of the releases carry the mark; an image built from source before the mark was kept in it carries none and is refused, so use the image of a release or build the current source. A node that still runs an older build is updated as usual.

To put any image on a node by cable (an older one, or to recover a node that cannot be updated over the network), connect the USB cable and run this on that source (`s3-wifi` for the Wi-Fi board; `COM5` is an example). The cable does not check the mark. Not tried on a board.

```powershell
idf.py -p COM5 -D "SDKCONFIG_DEFAULTS=sdkconfig.defaults;sdkconfig.board.s3-eth" flash
```

## 6. First start

Download the source code of the release (the "Source code (zip)" link of its page), extract it and, in its folder, build and run the logic against the simulator:

```powershell
cmake -S tests -B build/host
cmake --build build/host
ctest --test-dir build/host --output-on-failure
```

## 7. How to check it

`ctest` must report that all tests passed. This checks the logic on a computer, nothing about hardware. The bench tests to run once hardware exists are listed in [HARDWARE.md](HARDWARE.md).

## 8. What is not known

- The board, every pin, the voltages, the connectors and the power supply.
- The motors, sensors and drivers, and therefore any value that depends on them.
