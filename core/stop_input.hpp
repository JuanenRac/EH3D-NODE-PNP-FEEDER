// =============================================================================
// EH3D-NODE-PNP-FEEDER - core/stop_input.hpp
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>
// GPL-3.0-or-later - see LICENSE
// =============================================================================
// EH3D-NODE-PNP-FEEDER - core/stop_input.hpp
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D). GPL-3.0-or-later.
// The physical stop input of the node: what the level of its pin means, with no hardware. The button is a normally closed (NC) contact to ground, read through a pull-up:
// a closed loop reads low, and a loop that is open (the button pressed, a broken wire, an unplugged connector) reads high.
//  * The input is OFF by default: a board without the button has no pin to read, and a floating pin must not hold the node stopped.
//  * An open loop counts at the first reading, with no delay: a bounce can only make the node stop, never keep it running.
//  * A closed loop counts only after it has stayed closed for `release_ms`.
//  * The trip is LATCHED: closing the loop again does not clear it. A person resets it, and the reset is refused while the loop is open.
// Nothing here has been tried on a board.
#pragma once

#include <cstdint>

namespace pnp_feeder {

/// The values of the setting `stop_input`.
enum class StopMode { Off, Nc };

inline const char* stop_mode_text(StopMode m) { return m == StopMode::Nc ? "nc" : "off"; }

class StopInput {
public:
    /// One reading: `level_high` is true while the loop is open. Returns true when this reading is the one that latches the stop.
    bool update(bool level_high, std::uint32_t now_ms, std::uint32_t release_ms) {
        if (level_high) {
            const bool trips = !latched_;
            open_ = true;
            latched_ = true;
            closing_ = false;
            return trips;
        }
        if (!open_) return false;
        if (!closing_) { closing_ = true; closed_since_ = now_ms; }
        if (static_cast<std::uint32_t>(now_ms - closed_since_) >= release_ms) { open_ = false; closing_ = false; }
        return false;
    }

    /// The loop counts as open: pressed, broken, or not yet closed for long enough.
    bool open() const { return open_; }
    /// The stop was tripped and nobody has reset it.
    bool latched() const { return latched_; }
    /// The reset by a person: refused (false) while the loop is open.
    bool reset() {
        if (open_) return false;
        latched_ = false;
        return true;
    }

private:
    bool open_ = false;
    bool latched_ = false;
    bool closing_ = false;
    std::uint32_t closed_since_ = 0;
};

}  // namespace pnp_feeder
