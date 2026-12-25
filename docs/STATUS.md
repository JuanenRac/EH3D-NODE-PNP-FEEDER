# EH3D-NODE-PNP-FEEDER: status

## Current state

EH3D-NODE-PNP-FEEDER is the logic of a node, tested against a simulator. It has a settings file, the rules of the tape feeders, the words of the node on the network and a simulator, the frame of the chain bus and the three buses it can travel on (RS-485, CAN and I2C). The tests run on Windows and Linux in the CI. Nothing has moved a real tape feeder: the only firmware image is the panel one (`FIRMWARE.md`: web panel, network, Wi-Fi set-up over USB and signed update; it has never run on a board), the layer over the pins of the machine runs only with simulated pins, and nothing has been connected to a motor, a sensor or a bus.

## Capabilities

The official state of each capability is in `REQUIREMENTS.md`. The register has 111 requirements: 105 implemented, 6 prototype, 0 planned and 0 validated. By progress: 105 done, 6 partial, 0 pending and 0 blocked. This page never states a state that `REQUIREMENTS.md` does not.

## What is simulated

Everything that touches the world: the tape, the motor, the sensors and the bus (feeder), or the pump, the valves, the parts, the sensors and the axes (head). The numbers of the simulation are made up; no value in the settings has been tuned on hardware.

## Open questions

* Which bus a machine uses is a setting (`bus` = `rs485`, `can` or `i2c`); all three are written and tried against a simulator. Which one is best is decided on a bench: the table of bench tests in `HARDWARE.md` (F-11 to F-17) says what to measure for each, and the result of the same advances on each bus is the table that chooses.
* The chain is one node with up to 32 feeders behind it (decided). A small board in each feeder that is itself a node of the network is not planned.
* Whether the default actuator is a stepper or a servo; both are settings, the servo is only a calculation (millimetres to degrees, limits and strokes) and no driver sends an angle yet.
* Automatic addressing of the chain (`auto_address`, off by default) is written and tried against a simulator with the chain line between the feeders made up; the real wiring of that line, and whether it is a wire or a switch of the transceiver, is decided on a bench.
* Whether the frame stays our own (`eh3d.feeder/1`) or also speaks the protocol of another open feeder: the plan is to design our own and not to copy another.
