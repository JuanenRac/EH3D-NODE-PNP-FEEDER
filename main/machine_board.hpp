// =============================================================================
// EH3D-NODE-PNP-FEEDER - main/machine_board.hpp
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>
// GPL-3.0-or-later - see LICENSE
// =============================================================================
// The machine part on the ESP32-S3: the pins of core/feeder_machine.hpp on the chip and the port of the machine. Nothing here has run on a board.
#pragma once

#include "core/node_config.hpp"

namespace eh3d::machine {

// Starts the task of the machine when the settings switch it on and their text has no problem; else says why in the log and touches no pin.
void start(const config::Settings& settings);

// True while a tape or the chain may be moving: the periodic restart waits for it.
bool busy();

// True once the task of the machine is running: a new image is not confirmed without it when the settings switch the machine on.
bool running();

// Asks the task of the machine to stop the chain and the motor, and waits for it (half a second at most). Called before every restart the node makes on purpose.
void stop_for_restart();

}  // namespace eh3d::machine
