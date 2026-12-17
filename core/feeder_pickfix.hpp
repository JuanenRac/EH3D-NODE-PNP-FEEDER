// =============================================================================
// EH3D-NODE-PNP-FEEDER - core/feeder_pickfix.hpp
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>
// GPL-3.0-or-later - see LICENSE
// =============================================================================
// EH3D-NODE-PNP-FEEDER - core/feeder_pickfix.hpp
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D). GPL-3.0-or-later.
// The correction of the pick position of a feeder from the error that the lower camera measures: after a pick the camera says how far the part sat from the middle of the nozzle, and the
// pick position of that feeder moves a part of that way (`pick_fix_gain`), so that the pick walks to where the pockets really are. It is OFF by default, an error larger than
// `pick_fix_reject_mm` is a misreading and is never followed, the correction never goes beyond `pick_fix_max_mm` on either axis, and a feeder that reaches that limit is held for a person
// instead of going on. Nothing here moves anything: the program of the machine asks for the corrected position. The camera program is not part of this node; the errors are given.
#pragma once

#include <cmath>
#include <vector>

#include "feeder_config.hpp"

namespace pnp_feeder {

struct FixResult {
    bool ok = true;
    const char* why = "ok";
};

class PickFix {
public:
    explicit PickFix(const Settings& s) : cfg_(s), slot_(static_cast<std::size_t>(s.slots)) {}

    bool enabled() const { return cfg_.pick_fix_enabled; }

    /// The error that the camera measured for a pick at the feeder `slot` (1 to the number of slots): how far the part was from the middle of the nozzle, in millimetres (x, y of the machine).
    /// Refused with nothing changed when the correction is off, the slot does not exist, a number is not a number, the error is larger than `pick_fix_reject_mm` or the feeder is held.
    FixResult report(int slot, double err_x_mm, double err_y_mm) {
        if (!cfg_.pick_fix_enabled) return {false, "disabled"};
        if (!valid(slot)) return {false, "bad_slot"};
        if (!std::isfinite(err_x_mm) || !std::isfinite(err_y_mm)) return {false, "bad_value"};
        Slot& s = slot_[static_cast<std::size_t>(slot - 1)];
        if (s.held) return {false, "needs_person"};
        if (std::hypot(err_x_mm, err_y_mm) > cfg_.pick_fix_reject_mm) { ++s.rejected; return {false, "rejected"}; }
        const double max = cfg_.pick_fix_max_mm;
        double nx = s.dx + cfg_.pick_fix_gain * err_x_mm;
        double ny = s.dy + cfg_.pick_fix_gain * err_y_mm;
        bool limit = false;
        if (nx > max) { nx = max; limit = true; } else if (nx < -max) { nx = -max; limit = true; }
        if (ny > max) { ny = max; limit = true; } else if (ny < -max) { ny = -max; limit = true; }
        s.dx = nx;
        s.dy = ny;
        ++s.reports;
        if (limit) { s.held = true; return {false, "limit"}; }  // the pockets are further away than the correction may go: a person looks at the tape
        return {};
    }

    /// The correction of the feeder, in millimetres (0 for a feeder that does not exist or has none).
    double dx(int slot) const { return valid(slot) ? slot_[static_cast<std::size_t>(slot - 1)].dx : 0.0; }
    double dy(int slot) const { return valid(slot) ? slot_[static_cast<std::size_t>(slot - 1)].dy : 0.0; }
    bool held(int slot) const { return valid(slot) && slot_[static_cast<std::size_t>(slot - 1)].held; }
    int reports(int slot) const { return valid(slot) ? slot_[static_cast<std::size_t>(slot - 1)].reports : 0; }
    int rejected(int slot) const { return valid(slot) ? slot_[static_cast<std::size_t>(slot - 1)].rejected : 0; }

    /// The pick position of the feeder: the nominal one with its correction. With the correction off, or for a feeder that does not exist, the nominal position comes back unchanged.
    void apply(int slot, double nominal_x_mm, double nominal_y_mm, double& x_mm, double& y_mm) const {
        const bool use = cfg_.pick_fix_enabled && valid(slot);
        x_mm = nominal_x_mm + (use ? dx(slot) : 0.0);
        y_mm = nominal_y_mm + (use ? dy(slot) : 0.0);
    }

    /// A person re-loaded the tape or looked at the feeder: its correction goes back to nothing and it is free again.
    void reset(int slot) {
        if (valid(slot)) slot_[static_cast<std::size_t>(slot - 1)] = Slot();
    }

private:
    struct Slot {
        double dx = 0.0;
        double dy = 0.0;
        bool held = false;
        int reports = 0;
        int rejected = 0;
    };
    bool valid(int slot) const { return slot >= 1 && slot <= cfg_.slots; }

    Settings cfg_;
    std::vector<Slot> slot_;
};

}  // namespace pnp_feeder
