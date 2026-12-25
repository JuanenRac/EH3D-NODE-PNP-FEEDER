// =============================================================================
// EH3D-NODE-PNP-FEEDER - core/board.hpp
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>
// GPL-3.0-or-later - see LICENSE
// =============================================================================
// The pin table of the chip this image is built for (ESP32-S3: the profiles s3-wifi and s3-eth). No hardware.
#pragma once

#include "board_s3.hpp"

namespace eh3d::board {

constexpr const char* kChip = "esp32s3";
constexpr bool kHasWifi = true;

}  // namespace eh3d::board
