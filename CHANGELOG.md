# Changelog

All notable changes to this project are documented here.

## [Unreleased]

## [0.1.1] - Advances that are checked and stops that are confirmed (not tried on a board)

**Feeding:** an advance counts only when the tape is seen to move, long and interrupted moves are handled and the fraction of a step is kept.

**Safety:** a stop is not answered as done unless the feeders confirm it, a restart stops the machine first and the CAN bus recovers from a bus-off.

**Security and panel:** the copy of the settings asks for the password again and the settings can be exported and loaded back.

This version was not tried on a board.

**Maturity:** the manifest and the READMEs now say functional: the software does what they describe, checked on a computer.

### Added

- **The panel exports the settings and loads them back** (System page, not tried on a board): a file with all of them, to set up another board. Loading it only proposes its values in the Network page and the machine card; nothing is saved until Save. The node keeps its own id and name.

### Fixed

- **A first set-up that cannot be stored answers `500`** instead of `ok`, and the node does not restart.
- **A servo feeder checks that the tape moved too:** the pocket sensor has to leave its hole during the advance, as on a stepper feeder; a tape that stays ends in `FDR-J02` (no pocket) and nothing is counted. Checked only on the simulated board.
- **The motor keeps its current through a whole advance:** it was released after every 20 ms piece, about fifty times in one advance, which let the sprocket move back. It is still released when the advance ends, on a stop, a fault or a silent node.
- **A feeder left `empty` by one bad reading comes back with an acknowledgement** when the tape is there; a reel that ran out still needs its new count.
- **A tape that does not move is no longer counted as advanced:** a stepper feeder has to see the pocket sensor leave its hole during the advance, the driver is told the speed below which it signals a stall (and is told its set-up again before every advance), `pin_motor_diag` is required and `motor_stall_threshold = 0` is refused. A settings text of a stepper feeder without `pin_motor_diag` now drives nothing.
- **The end of an advance is judged after the last step has left:** the pocket was looked at with up to 20 ms of tape still to move, which failed good advances at 30 mm/s and above and lost a stall on the last piece.
- **A stop no longer answers `ok` when no feeder heard it:** each feeder is asked on its own; without every confirmation the answer is `503`, the heartbeat goes silent so that the missed one stops by itself and no advance is taken for that time.
- **A tension sensor that cannot be read stops the feeder** (`FDR-T03`) instead of keeping the value of fabrication.
- **A restart stops the machine first:** every restart made on purpose stops the chain and the motor, the periodic one waits for a move to end, and a node that starts sends a stop before anything else.
- **The part of a step left over after an advance is kept for the next one**, so a number of steps per millimetre that is not whole no longer drifts.
- **The CAN bus comes back after a bus-off:** the controller is asked to recover, with a growing wait, the node looks for its feeders again and counts the tries (`bus_recoveries`).
- **A feeder that stops answering in the middle of an advance is told to stop**, and the answer is `move_unknown` instead of `no_answer`, so that the order is not simply repeated. A feeder also takes at most 10 ms of tape in one turn, so that it answers within the wait of the node.
- **A feeder that restarts no longer advances with the pitch of fabrication unnoticed:** the node sends again the pitch that was set by an order before every advance. The node keeps it only while it runs.
- **A move stopped half way no longer looks like nothing happened:** the parts that went by are counted off and the feeder holds `FDR-P01` (position unknown) until it is acknowledged. A feeder that loses power in a move still cannot say it.
- **A long advance is no longer cut by the time of fabrication:** the limit of an advance grows with its distance and the speed, and is measured with the clock.
- **A restart really waits for the machine to be stopped:** the flag that says the task of the machine runs was never set, so no restart asked it to stop anything.
- **A new image is confirmed only with the machine part running** when the settings switch it on: after 60 s with the panel up and the node reachable; otherwise the node goes back to the previous image. Not tried on a board.
- **Connections that say nothing no longer hold up the chain:** the port of the machine takes what has arrived and returns, keeping up to four connections for later turns, so a stop behind them is served. Not measured on a board.
- **`test.bat` answers with a failure when something fails**, and does not wait for a key when `NOPAUSE` is set.
- **The manual and the wiring guide describe what exists**, in the eight languages: the web panel, the port of the machine (8080) and the proposed pins of a feeder.

None of this has run on a board.

### Security

- **The copy of the settings, with its passwords and token, asks for the password again:** `GET /api/v1/config/export` is gone; it is `POST` with `password`, and wrong ones are counted like those of a login.
- **The setup code is printed on the USB console only:** the reminder of a node with no user was written to the log, which the panel shows to accounts that only look.
- The port of the machine names the answer `429` (`Too Many Requests`) instead of `Error`.

### Changed

- The workflows use the current releases of the artifact upload, artifact download and build attestation actions, the same ones other repositories of the suite use, so that no step runs on the retired Node 20 runtime.

## [0.1.0] - I2C and servo feeders, off by default

### Security

- **Panel passwords are hashed with more rounds:** PBKDF2 goes from 10000 to 20000 rounds for a user made or a password changed from now on, and each stored user says its own number, so passwords stored before still open (change one to re-hash it). The check no longer holds up the reading of the settings. A password changed by this version does not open on an older image. The time of a login has never been measured: never run on a board.
- **The node's own network is no longer keyed with the set-up code:** the first set-up takes a password of 12 characters or more for it (`ap_password`, optional), and without one the node makes a random one of 16 and shows it once, in the panel and on the USB console; the rescue network uses that password too. A node already set up keeps its password: change it in the panel if it is still the set-up code. Never run on a board.

### Added

- **The machine part drives I2C and a servo (off by default, never run on a board):** with `bus = i2c` the node is the master and clocks the two lines itself over `pin_i2c_sda` and `pin_i2c_scl` (open drain, a slave may hold the clock up to `i2c_stretch_limit_us`, an answer left over from an order that was given up is read away), and a feeder is a slave on the I2C controller of the chip at `i2c_base_addr` plus its address, also hearing the general call. With `actuator = servo` a feeder sends 50 Hz pulses on `pin_servo` (`servo_pulse_min_us`, `servo_pulse_max_us`, `servo_settle_ms`): no pulse at power-up, at rest or after a stop, one stroke after another during an advance, and the pocket and film are looked at only after the last stroke; a servo cannot retract. Run only against the simulated pins of `core/feeder_twin.hpp`.
- **The machine part of the firmware, off by default and never run on a board:** `main/machine_board.cpp` runs the logic of `core/` over pins named in the settings (panel, System page, eight languages), as the node at the head of the chain (RS-485 or CAN, its words on port 8080 with their own token, stop button) or as one feeder (step and direction motor with its driver set over a UART, tension, tape, pocket and film sensors, stall line, identify LED, automatic addressing). Every output starts off, a settings text with any problem drives nothing, and a feeder is not started with a sensor or motor pin missing. I2C and the servo are not in it. It has run only against the simulated board (`core/feeder_twin.hpp`, thirteen new tests). The guides say so in the eight languages, and the scope, contract, requirements and architecture pages no longer say that it is not written.

### Fixed

- The number of tests in the eight READMEs was one behind the code; a test of the repository now counts them and fails when a README is left behind.

## [0.0.9] - Experimental first release, not tried on a board

### Changed

- **The releases carry firmware images (experimental, never tried on a board):** `firmware-build.yml` makes for `s3-eth` and `s3-wifi` the `-app.bin` and `-complete.bin` images, unsigned and each naming its board, with `SHA256SUMS`, a build manifest and a build-provenance attestation; they are signed outside GitHub. The flashing guide (eight languages) and the README say how to check and write them.

### Security

- **CHANGE OF BEHAVIOUR: the panel update refuses a firmware image that names no board (`wrong_firmware`; tested on a computer, not on a board):** `kRequireMark` is on. No release has published an image of this node; images built from source before the mark was kept in them are refused and can only be put on a node by cable (see the wiring and flashing guide). `main/node_guard.cpp` now keeps the mark in the image by itself (`start()` reads it through a volatile pointer, so the linker cannot drop it) and refuses to compile when the mark and the board of the build differ.

### Fixed

- **The image now carries the mark of its board:** the text `EH3D-BOARD-MARK:<board>` was declared but referenced by nothing, so the linker left it out and the panel update accepted the image of the other board profile (`s3-eth` on `s3-wifi` and the reverse) as one with no mark. The start-up log now says it, and `firmware-build.yml` fails when an image does not name its own board. Images built before this change carry no mark. Never run on a board.
- **The flashing section of the wiring guide (eight languages) no longer names an old release:** the file names are given for whatever release is downloaded. A comment of `sdkconfig.defaults` that named another node was corrected.

### Added

- **A web administration panel, the Wi-Fi set-up over USB (Improv) and a signed firmware update, in a new panel firmware for the ESP32-S3:** `main/`, `panel/` (eight languages) and the shared base of the suite, with users, sign-in (with limits on wrong passwords), network and access point settings, restart, factory reset and log, over HTTP or HTTPS and for private networks only. An uploaded image is installed only with the signature of the EH3D release key, for this node and board and with a newer version. The firmware configures no output of the machine and does not serve the words of the contract. It builds with ESP-IDF 5.5.5 and **has never run on a board**. See `docs/FIRMWARE.md`.
- **Proposed pins for the machine part** in the wiring guide (eight languages): proposed, not verified on any board.

## [0.0.8] - Physical stop input, off by default, and documentation

### Changed

- **One word for one thing in the translations:** Spanish says "archivo" (it said "fichero" in places). The term the suite already used most was taken; no native speaker reviewed it.
- **The workflows are checked by zizmor, as advice:** `.github/workflows/zizmor.yml` calls the shared reusable workflow, pinned by its full commit; only a finding of high severity fails the run, and everything from low severity up is listed in the summary of the run.

### Added

- **A configurable physical stop input** (`stop_input` = `off` or `nc`, `stop_pin`, `stop_release_ms`; off by default): a press or a broken wire stops every feeder at once, ends the heartbeat, refuses every move and is latched until the loop is closed and `POST /api/feeder/ack` is sent (refused with `stop_pressed` while open). `GET /api/status` says `stop_input`, `stop_pin`, `stop_open` and `stop_latched`. Checked on the simulator only (press, broken wire, bounce, power-up, press during an advance); not tried on a board, and there is no firmware yet: the bench test is F-18 of `docs/HARDWARE.md`.
- A wiring and flashing guide in eight languages (`docs/WIRING_AND_FLASHING.md` and its translations): board, pins, power, inputs and outputs, the physical stop, how to flash the published files and how to check the result; what is not known is said so. Linked from the user manual.

### Fixed

- **The documentation matches the code:** the status, the scope and the README files say that there is no firmware image and that the drivers of the stepper, the sensors and the buses run only with simulated pins, instead of saying that they are not written.

## [0.0.7] - Token limits, stop without a token and frame reading in the simulator
### Added

- A user manual in eight languages (`docs/USER_MANUAL.md` and its translations), written from the code: wiring as the code defines it, first setup, interfaces, settings, safety, errors, limits and what was never tried on real boards.
### Added

- **A web administration panel and the Wi-Fi set-up over USB (Improv), in a new panel firmware for the ESP32-S3:** `main/`, `panel/` (eight languages) and the shared base of the suite, with users, sign-in (with limits on wrong passwords), network and access point settings, restart, factory reset and log, over HTTP or HTTPS and for private networks only; Improv takes a network only while the node has no user. It drives no output of the node and does not serve the words of the contract. Nine host tests of what it decides and five of the panel files; the firmware sources were checked for syntax against ESP-IDF 5.5.5 and have **not been built in CI or run on a board**. See `docs/FIRMWARE.md`; `.github/workflows/firmware-build.yml` is started by hand.

### Security

- **The token has a least length and a brake on it:** a token must be 8 to 64 characters (or none, and then the node refuses what moves). A source that sends `token_brake_tries` (5) wrong tokens in a row is refused with `429` for `token_brake_first_wait_ms` (1 s), doubling up to `token_brake_max_wait_ms` (300 s); the right token puts the count back. The firmware hands the address of the request to `Node::handle`. Tests cover the doubling, the other sources, the stop of a refused source and a brake of zero tries.
- **A stop needs no token (setting `open_stop`, on):** `POST /api/feeder/stop` is taken with no token, at most once every `open_stop_gap_ms` (250 ms), and does not count as hearing the server. Off, it needs the token like the other orders.

### Changed

- The "what is not written" note of the README (eight languages) no longer says that the automatic addressing of the chain is not written: it is written and off by default (`auto_address`), on a simulated line.
- The README now starts with the name and e-mail of the author.

- **A frame of the chain is read from the CAN and the I2C bus (simulator only):** `CanDriver::receive` takes the CAN frames of one identifier from the controller and puts one frame of the chain together (frames of other identifiers are left out, a piece out of order is counted as an error, a frame cut short waits for the next call, a bus-off controller drops what was gathered), and `I2cDriver::read` reads the head, the payload and the check of a frame as the head says, does not acknowledge the last byte and always gives the stop. Simulated ports only: no controller, master or transceiver was tried.

## [0.0.6] - CAN and I2C drivers, the layer over the pins, the pick position from the camera, addresses from the order of the chain and the servo limits, all on the simulator

- **The CAN controller and the I2C master have drivers (simulator only):** in `core/feeder_firmware.hpp`, `CanDriver` cuts a frame of the chain into CAN frames with an identifier of 11 bits, offers each one up to a few times (1 to 8), sends nothing after a piece that was lost, leaves a bus-off controller alone and adds up the time of the frames at the bit rate of the settings; `I2cDriver` writes a frame to a 7-bit address (8 to 119, or 0 for all) needing the acknowledge of the address and of each byte, always gives the stop once a start was made, does not start on a bus that somebody else holds and adds up the clocks at the clock of the settings. An empty frame, a frame over the longest and a bad address or identifier are refused with nothing written. Written against simulated ports, with 5 new tests: no controller, master or transceiver was tried, and the reading of a frame from either bus is not written yet. PNPF-051 stays partial in the register.

- **The layer between the pins and the rules of the node (simulator only):** `core/feeder_firmware.hpp` has the stepper driver (it counts the steps it sends from `steps_per_mm`, never goes past 20 kHz or 20000 steps in a move, stops at a stall and says how far the tape went and why), the reading of the tape sensors (the median of the tension and the majority of each switch over a few samples, a sample out of range thrown away and counted, a noisy reading keeps the last good one, a stall only when two samples agree), the direction line of RS-485 (raised before the first byte, held while the last bit leaves, always released, a frame that is empty or too long refused) and the words of the network (`serve_http` turns the bytes of a request into the request line and the token of the `Authorization: Bearer` header, refuses a request that is too long, cut short or with a body, and writes the answer as HTTP; the settings in storage are read and a text that cannot be read gives the defaults). The pins are simulated ports: no motor, sensor or transceiver has been tried and nothing was built into firmware. Thirteen new tests in `tests/test_firmware.cpp`; PNPF-048 to PNPF-051 are now partial in the register (the CAN controller and the I2C master are not written).

- **The pick position can follow the error of the lower camera (simulator only, off by default):** `pick_fix_enabled`, `pick_fix_gain`, `pick_fix_max_mm` and `pick_fix_reject_mm` in `feeder.cfg.example`; `core/feeder_pickfix.hpp` moves the pick position of a feeder a part of each measured error, never past the limit on either axis, never follows an error larger than the rejection limit (a misreading) and holds a feeder that reaches the limit until a person resets it. The errors are given: no camera is connected, no route of the network takes them and nothing was measured on a machine.
- **The feeders can get their address from the order of the chain (simulator only, off by default):** with `auto_address = 1` the feeders start without an address and the node gives 1, 2, 3... one by one (`ASSIGN` to 0xFE, `RELEASE` to all). The next feeder can take its address only after the node has used the one before it, so an answer that is lost never gives two feeders the same address, and the search stops at the first feeder that does not answer. A release stops whatever moves. It works on RS-485 and CAN and is refused on I2C. The line between the feeders is simulated; nothing is wired. Eleven new tests.
- **The servo actuator is now a calculation:** `servo_min_deg` and `servo_max_deg` limit the horn, an advance longer than one stroke is cut in equal strokes, and the settings refuse a minimum that is not below the maximum. No servo is driven yet.
- **No workflow runs on a timer any more:** the scheduled triggers (and the notice sent to the central dashboard, where there was one) are removed, so GitHub Actions only works on the software of this repository when it changes or when a person starts it.

## [0.0.5] - The token goes only in the header, and the maturity says what there is

- **Every code file carries the header of authorship with the mail of the author:** the name of the repository and the path of the file, the author with his mail and the licence; `tools/headers.py` writes it (`--write`) and `tools/ci_validate.py` fails on a code file without it.
- **The validation of the repository refuses the address of a real machine of the workshop:** `tools/ci_validate.py` (the shared copy) fails when a tracked file holds it and asks for an address of the documentation range (192.0.2.0/24).
- **The token goes only in the header:** a request with the token in the address (`?token=`) is refused, so the token no longer stays in the logs of a proxy or a browser; the server already sends it as `Authorization: Bearer`.
- **The maturity says what there is (scaffolding):** the rules of the node are written and tested on a computer, but the firmware of the board is not written; the manifest and the eight README files no longer say functional.
- **Dependabot keeps the pinned actions up to date.**

## [0.0.4] - A moving tape can be stopped and a silent server is watched (host tests, no board)

- **A stop reaches a tape that is moving (safety):** while the node waited for the end of an advance it heard nothing, so a stop could not be given. It now listens through the bus (`Bus::listen`, for the transport to fill), carries out a stop, answers other orders `busy`, and an advance that was stopped is answered `stopped`, never as done. On the simulator only.
- **The watch over the server runs during a move and before a late request counts (safety):** a server lost in the middle of an advance stops the chain and the advance is answered `safe_state`, and a request that ends a silence longer than `server_lost_ms` no longer hides it.
- **A feeder disabled by too many faults stays disabled when the node is lost (safety):** the link watch turned it into the safe state, and a plain acknowledgement then let it move again without `reenable=1`.
- **A request that arrived cut short or with an unreadable field is no longer an order (safety):** a request line without its HTTP version is `400`, and so are `ack?slot=` (it was read as the acknowledgement of the whole node) and `count=` without a value. Seven new tests.

## [0.0.3] - Says its link time and works on while the server waits (simulator only)

- **The shared lessons check reads only what is part of the repository:** what git ignores, and folders such as `managed_components` that a firmware build downloads, are no longer analysed, so the local validation no longer fails over downloaded code.
- **The node says how long it goes without being asked:** `GET /api/status` has `server_lost_ms`, the value of the settings the node runs with, with or without the token, so a server can tell when it asks too slowly. Two new tests, on the simulator only; nothing has run on a board.
- **The READMEs say what the node is today:** it works in simulation with tested logic, with no firmware and no hardware; they no longer call it a scaffold.
- **A long advance no longer sends the other feeders to their safe state (fix):** while the node waited for the end of a move it sent no heartbeat, so a move longer than `link_lost_ms` (eight large pitches, or a slow speed) left every other feeder of the chain holding `FDR-L01` until a person acknowledged it. The heartbeat now goes on during the move. One new test, on the simulator only.
- The shared workflow checker (`tools/workflow_hygiene.py`) is the current one of the documentation hub: the filters under a trigger (branches, paths, types) are no longer read as events.

## [0.0.2] - Three buses for the feeders, a pressure sensor or a vacuum switch for every nozzle and the lock of the X and Y axes

- **Three buses under one frame:** the chain can be wired with RS-485, CAN or I2C, chosen with `bus` in `feeder.cfg`, and the frame `eh3d.feeder/1` is the same on all of them; the node says its bus in the status.
- **RS-485:** the direction line of the transceiver and its turnaround are modelled, with the baud rate and the turnaround as settings.
- **CAN:** a frame is cut in pieces of seven bytes, each in a CAN frame with an identifier that names the feeder, and put back together; a lost or misplaced piece loses the frame and is counted; the bit rate and the first identifier are settings.
- **I2C:** each feeder has a 7-bit address from a settings base, a feeder that is not there does not acknowledge, a feeder may hold the clock up to a limit that is a setting, and the general call reaches all of them.
- **Limits of the chain:** up to 32 feeders on any bus; a chain that does not fit its bus, or a rate so slow that a frame does not fit in the reply time, goes back to the defaults with the key named.
- **Faults that can be put on a bus** with a fixed seed: lost, damaged and late frames, a bus held by somebody else, two talkers at once, a clock held too long and a cut cable; the status counts what was busy or collided.
- **Documents:** the page of the contract has a section on the buses and what changes in the wiring, the length and the rate; the hardware page has a bench test for each bus.
- **Tests:** 34 new tests for the buses, 102 in all.

## [0.0.1] - The logic of the node and its simulator

- **The settings of the node:** `feeder.cfg` with safe defaults (no token, no backward move, the pocket and the film checked), a pitch of 2, 4, 8, 12 or 16 mm, ranges for every value, and a refusal with the key for a value out of range or a key nobody knows.
- **The frame `eh3d.feeder/1` of the chain bus:** an address, a command, a sequence number and a CRC-16, a reader that finds the next frame after noise, and a repeat that never makes the same move twice.
- **The feeder:** advance, count, a tape that ends, a jam, a slack or tight tape, a cover film that is not peeled, a pocket that is not found, a feeder that disables itself after too many faults, and a safe state when the node is lost.
- **The chain and the node:** repeats and discovery, an advance that is followed until the move is over, the words of the node over HTTP behind a token, the stop of the chain when the server is not heard, and a self-check with codes.
- **A simulator of the chain** with a tape, sensors and a bus that loses and damages frames, with a fixed seed.
- **68 tests** and a register of 54 requirements that names the test of each; the page `docs/CONTRACT.md` is read by a test and cannot go stale.
- **Ten plain helpers of the firmware base** of EH3D-COMMON, kept identical by its tool; the firmware itself is not written.
