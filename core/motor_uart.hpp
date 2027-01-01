// =============================================================================
// EH3D-NODE-PNP-FEEDER - core/motor_uart.hpp
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>
// GPL-3.0-or-later - see LICENSE
// =============================================================================
// The bytes that set a TMC2209-class stepper driver over its one-wire serial line: a write datagram is sync, address, register with the write bit, four data bytes and a CRC.
// Taken from the public data sheet of the family; not checked against a driver.
#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace pnp_feeder::motor_uart {

constexpr std::uint8_t kSync = 0x05;
constexpr std::uint8_t kRegGconf = 0x00;
constexpr std::uint8_t kRegIholdIrun = 0x10;
constexpr std::uint8_t kRegSgthrs = 0x40;
constexpr std::uint8_t kRegTcoolthrs = 0x14;  // the stall output only works below this speed period: 0, the value of fabrication, never signals
constexpr std::uint8_t kRegChopconf = 0x6C;
constexpr int kMaxAddress = 3;

using Datagram = std::array<std::uint8_t, 8>;

/// CRC-8 with polynomial 0x07, the bits of each byte taken from the lowest one.
inline std::uint8_t crc8(const std::uint8_t* data, std::size_t length) {
    std::uint8_t crc = 0;
    for (std::size_t i = 0; i < length; ++i) {
        std::uint8_t byte = data[i];
        for (int bit = 0; bit < 8; ++bit) {
            if (((crc >> 7) ^ (byte & 0x01)) != 0) crc = static_cast<std::uint8_t>((crc << 1) ^ 0x07);
            else crc = static_cast<std::uint8_t>(crc << 1);
            byte = static_cast<std::uint8_t>(byte >> 1);
        }
    }
    return crc;
}

inline Datagram write_datagram(std::uint8_t address, std::uint8_t reg, std::uint32_t value) {
    Datagram d{kSync,
               address,
               static_cast<std::uint8_t>(reg | 0x80),
               static_cast<std::uint8_t>(value >> 24),
               static_cast<std::uint8_t>(value >> 16),
               static_cast<std::uint8_t>(value >> 8),
               static_cast<std::uint8_t>(value),
               0};
    d[7] = crc8(d.data(), 7);
    return d;
}

/// The MRES field for a number of microsteps (1, 2, 4 ... 256); -1 when it is not one of them.
inline int mres_code(int microsteps) {
    for (int code = 0; code <= 8; ++code)
        if ((256 >> code) == microsteps) return code;
    return -1;
}

/// What the driver is told at the start: the serial line in charge, the microsteps, the current (percent of the full scale of the driver; a standstill current of half of it) and
/// the threshold of the stall signal.
inline std::vector<Datagram> driver_setup(std::uint8_t address, int microsteps, int current_pct, int stall_threshold) {
    const std::uint32_t run = static_cast<std::uint32_t>(current_pct * 31 / 100);
    const std::uint32_t hold = run / 2;
    const std::uint32_t gconf = (1u << 6) | (1u << 7);  // the serial line decides: PDN is the line, the microsteps come from the register
    const std::uint32_t chopconf = 0x10000053u | (static_cast<std::uint32_t>(mres_code(microsteps)) << 24);
    return {write_datagram(address, kRegGconf, gconf), write_datagram(address, kRegChopconf, chopconf),
            write_datagram(address, kRegIholdIrun, hold | (run << 8) | (8u << 16)), write_datagram(address, kRegTcoolthrs, 0xFFFFFu), write_datagram(address, kRegSgthrs, static_cast<std::uint32_t>(stall_threshold))};
}

}  // namespace pnp_feeder::motor_uart
