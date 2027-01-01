# The firmware

This firmware carries the administration panel and the network of the node, and the machine part: the logic of `core/` over the pins of the board. **The machine part is off until it is switched on, and it has never run on a board**: it has run only against the simulated board of the tests (`core/feeder_twin.hpp`, `tests/test_machine.cpp`). It builds for the ESP32-S3 with ESP-IDF 5.5.5 (profiles `s3-eth` and `s3-wifi`).

## The machine part

In the panel, System page, card "Machine" (administrators; `PUT /api/v1/config` with `machine.enabled`, `machine.config` and `machine.token`): a switch (off), a token of 8 to 64 characters (stored in the node, never read back) and the settings as `key = value` lines: the keys of `feeder.cfg.example` plus the ones below. A change applies after a restart. **If any line has a problem, nothing is driven at all.** With `pocket_check` on, a stepper feeder also has to see the pocket sensor leave its hole during an advance: a sensor that sees the same hole all the way is a tape that did not move (a servo feeder is not watched this way). All pins default to none; pins of the flash, the PSRAM, USB, the cable chip of `s3-eth` and the boot pins are refused, and so is a pin named twice.

`role = node` (the default) is the head of the chain: it answers the words of `CONTRACT.md` on its own port (`port`, 8080 unless the settings say otherwise; plain HTTP, with its own token, only for `admin_sources`) and talks to the feeders. `role = feeder` is one feeder of the chain: it moves its motor and reads its sensors, and is not started unless all of them are wired.

| Setting | What it is |
|---|---|
| `pin_rs485_tx`, `pin_rs485_rx`, `pin_rs485_de` | the RS-485 transceiver (`bus = rs485`) |
| `pin_can_tx`, `pin_can_rx` | the CAN transceiver (`bus = can`) |
| `pin_i2c_sda`, `pin_i2c_scl` | the two lines of I2C (`bus = i2c`), with pull-up resistors on the bus; the node drives them open drain, a feeder is a slave with a `feeder_address` not above `slots` |
| `pin_servo`, `servo_pulse_min_us`, `servo_pulse_max_us`, `servo_settle_ms` | feeder with `actuator = servo`: the signal of the servo (50 Hz), the pulse at 0 and at 180 degrees (1000 and 2000 us) and the time given to each end of a stroke (300 ms); the motor pins are then not used |
| `feeder_address` | feeder: 1 to 32 (not needed with `auto_address`, which needs `pin_chain_in` and `pin_chain_out`) |
| `pin_step`, `pin_dir`, `pin_motor_enable`, `motor_enable_active_low`, `dir_invert`, `pin_motor_diag` | feeder: the motor and its stall line. `pin_motor_diag` is required with `actuator = stepper`: without it a held motor would count as an advance |
| `pin_uart_tx`, `motor_uart_addr`, `motor_uart_baud`, `motor_current_pct`, `motor_microsteps`, `motor_stall_threshold` | feeder: the set-up of a TMC2209-class driver over one wire (from the public data sheet; not checked on a driver), sent again before every advance. `motor_stall_threshold` 0 is refused with the driver set over the wire: it never signals a stall |
| `pin_tension` (GPIO 1 to 10), `pin_tape`, `pin_pocket`, `pin_film`, `tape_active_low`, `pocket_active_low`, `film_active_low` | feeder: the sensors (a digital input is pulled towards its idle level) |
| `pin_led` | feeder: the LED that blinks on identify |

The stop button of the node uses `stop_input` and `stop_pin`. At reset every pin floats: the drivers and transceivers need their own pull resistors.

A servo gets no pulse at power-up, at rest and after a stop or a fault; an advance is one stroke after another between `servo_min_deg` and the angle of the advance, and it is counted only after the last one. Each stroke takes twice `servo_settle_ms`, so `advance_timeout_ms` of the node must cover all the strokes of its longest advance. It cannot retract (`retract_enabled` is refused), it has no stall line, and the mechanics decides on which half of the stroke the tape moves.

On I2C a feeder wakes as soon as a frame arrives and the controller holds the clock until the answer is written; a feeder busy with its motor for longer than `i2c_stretch_limit_us` is asked again.

## What the panel has

* **Web panel** on port 80 (and HTTPS on 443 with a certificate the node makes for itself), in eight languages: first set-up with the code of the USB console, users (administrator and viewer), network (cable or Wi-Fi, fixed or DHCP address, own access point, search of networks), restart, factory reset and log. The panel answers private networks only, unless `admin_sources` says more.
* **Panel passwords** are kept only as a salted PBKDF2-HMAC-SHA256 hash, 20000 rounds; each user stores its number of rounds, so one stored by an earlier version (10000) still logs in and takes the new number when the password is changed. The panel answers nothing else while it checks a password, and that time has not been measured on a board.
* **Wi-Fi set-up over USB** with Improv (ESP Web Tools): it takes a network only while the node has no user yet.
* **Recovery:** with no user the node opens the access point `EH3D-SETUP-...` (password: the set-up code); after the set-up the node's own network has a password of its own, given in the form (12 characters or more) or made by the node and shown once, in the panel and on the USB console, never the set-up code; without an address for 90 s it opens the `EH3D-SETUP-...` network again, with the password of the own network (the set-up code only if none is stored). A node set up by an earlier version keeps the password it has: change it in Network if it is still the set-up code; holding BOOT for 8 s in the first 30 s after power-up erases settings and users.
* **Signed firmware update** (administrators, System page): the image and its `.sig` of the EH3D release key (`ssh-keygen -Y sign -n eh3d-release`) are sent; the node installs it only when the signature covers it, it is the firmware of this node for this board and its version is newer. An image built for the other board profile is refused by the board mark it carries; an image with no mark (built before the mark was kept in the image) is refused too, and can only be put on a node by cable (see [WIRING_AND_FLASHING.md](WIRING_AND_FLASHING.md)). There is no setting that accepts an unsigned image. A new image that does not confirm itself is rolled back by the boot loader. The public key is in `core/release_sig.hpp`; the private key is not in any repository.
* **Not there:** update from the releases on GitHub (the node does not look for them; an image is uploaded by hand), change of slot from the panel. The words of `CONTRACT.md` are not on the port of the panel: the machine part answers them on its own port.

## Boards and build

ESP32-S3 with 16 MB of flash, profiles `s3-eth` (W5500, PoE) and `s3-wifi` (`sdkconfig.board.<board>`). Build with ESP-IDF 5.5.5:

```
idf.py -D "SDKCONFIG_DEFAULTS=sdkconfig.defaults;sdkconfig.board.s3-eth" build
```

`firmware-build.yml` (started by hand) builds both profiles and fails when an image does not name its own board or carry the version of `eh3d.project.json`. It keeps one artifact with `eh3d-node-pnp-feeder-<version>-<board>-app.bin` and `-complete.bin`, `SHA256SUMS` and `build-manifest.json`, with a build-provenance attestation. It uses no signing key: the images come out unsigned and are signed outside GitHub before they are released. With `dry_run` off it also prepares a draft release of the unsigned files.

## Flashing and first use

Write the `-complete.bin` image of your board at address `0x0` with `esptool` (see [WIRING_AND_FLASHING.md](WIRING_AND_FLASHING.md)), open the USB console, join the set-up access point, open `http://192.168.4.1/` and give the code of the console; or give the Wi-Fi network from a page with ESP Web Tools before there is a user.

## Files of the shared base

These are copies of `EH3D-COMMON/firmware_base`, changed there and not here: `core/{admin_sources,board_mark,board_s3,config_common,improv,netplan,node_guard,node_settings,web_policy}.hpp`, the `main/` files `api_shared`, `board_ethernet`, `clock_sync`, `entropy`, `log_buffer`, `network`, `node_guard`, `node_store`, `psram_mem`, `task_health`, `tls_cert` (sources and headers), `main/improv_serial.hpp` and `tools/pack_panel.py`. The files of this node are `core/board.hpp`, `core/node_config.hpp`, `main/app_main.cpp`, `core/{ed25519_verify,release_sig,upload_sig,ota_slot}.hpp`, `main/slot_flash.hpp`, `main/web_server.*`, `main/improv_serial.cpp`, `main/machine_board.*`, `core/{feeder_machine,motor_uart,feeder_twin}.hpp` and `panel/`.

## To check on a board

The set-up over the access point and over USB, a signed update and a refused one, the way back after a bad image, the cable and the Wi-Fi, HTTPS, the BOOT button, a long run and the free memory. Of the machine part, everything: each pin and its level at reset and at the start, the bus between two boards (on I2C with its pull-ups, F-15 and F-16), the servo (F-19), the motor, the step timing, the bytes to the driver, each sensor, the stall line, the stop button and the safe states.

The proposed pins of the machine part are in [WIRING_AND_FLASHING.md](WIRING_AND_FLASHING.md): proposed, not verified on any board, and not set by default.
