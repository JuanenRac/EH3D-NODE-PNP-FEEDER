# EH3D-NODE-PNP-FEEDER: not yet

Good ideas that are not in the current version. Writing them here keeps anybody from implementing them early or twice.

| Idea | Why not yet | Revisit when |
|---|---|---|
| The firmware for the board | The logic and the layer over the pins (`core/feeder_firmware.hpp`: the words of the network, the stepper, the sensors and the RS-485 direction line) run on a computer with simulated pins; the panel and update parts of the shared base are imported when the firmware is built | the first board is chosen |
| A motor driver and the tape sensors on a bench | The drivers are written against simulated pins; the current, the speed, the thresholds and the stall line need a motor and sensors on a bench to be tuned, and the reading of a frame from the CAN controller and from the I2C master is not written | a bench with one feeder is there |
| Another bus, or two buses at once | The chain uses one of RS-485, CAN or I2C, chosen in the settings; a mixed chain needs a bridge that nobody asked for | a machine needs a feeder on a bus the node does not speak |
| The wiring of the line that gives the order of the chain | Automatic addressing is written against a simulated line from each feeder to the next; the pin, the levels and the timing need a board | the wiring of the chain is decided |
| Driving a servo | The angles and strokes are calculated; no driver sends them | a bench with a servo feeder is there |
| A feeder for trays, tubes or loose parts | This node is for tape; the pick-and-place program already models the other kinds as data | someone needs a powered tray |
| The correction of the pick position fed by the real lower camera | The calculation exists (`core/feeder_pickfix.hpp`, off by default) on errors that are given; the camera program does not send them yet, no route of the network takes them and a feeder that moves in two axes does not exist | after the live camera |
| A compatible mode with the protocol of another open feeder | The plan is to design our own frame and not to copy another | somebody asks for it and the licence allows it |
