// =============================================================================
// EH3D-NODE-PNP-FEEDER - core/feeder_servo.hpp
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>
// GPL-3.0-or-later - see LICENSE
// =============================================================================
// EH3D-NODE-PNP-FEEDER - core/feeder_servo.hpp
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D). GPL-3.0-or-later.
// The servo actuator on paper: how many degrees of the horn move the tape one millimetre (`servo_deg_per_mm`), the lowest and the highest angle the horn may be sent to
// (`servo_min_deg`, `servo_max_deg`) and, because a horn turns only so far, how an advance longer than one stroke is cut in strokes. No hardware is touched here; the strokes
// are sent to the pin of the servo by feeder_machine.hpp. No servo has been tried.
#pragma once

#include <cmath>

#include "feeder_config.hpp"

namespace pnp_feeder {

struct ServoPlan {
    bool ok = false;               // false when the distance cannot be made (zero, negative or not a number)
    int strokes = 0;               // how many strokes the advance takes
    double degrees_per_stroke = 0; // the angle of each stroke, never above the stroke the limits allow
    double end_deg = 0;            // the angle the horn is sent to at the end of a stroke (inside the limits)
};

/// The angle that moves the tape `mm` millimetres.
inline double servo_degrees_for_mm(double mm, const Settings& s) { return mm * s.servo_deg_per_mm; }

/// The longest tape move one stroke makes, in millimetres.
inline double servo_stroke_mm(const Settings& s) { return (s.servo_max_deg - s.servo_min_deg) / s.servo_deg_per_mm; }

/// Keeps an angle inside the limits of the settings.
inline double servo_clamp(double deg, const Settings& s) { return deg < s.servo_min_deg ? s.servo_min_deg : (deg > s.servo_max_deg ? s.servo_max_deg : deg); }

/// Cuts an advance of `mm` millimetres in equal strokes that each fit inside the limits.
inline ServoPlan servo_plan(double mm, const Settings& s) {
    ServoPlan p;
    if (!(mm > 0.0) || !std::isfinite(mm)) return p;
    const double stroke = servo_stroke_mm(s);
    if (!(stroke > 0.0)) return p;
    int n = static_cast<int>(std::ceil(mm / stroke - 1e-9));
    if (n < 1) n = 1;
    p.ok = true;
    p.strokes = n;
    p.degrees_per_stroke = servo_degrees_for_mm(mm / n, s);
    p.end_deg = servo_clamp(s.servo_min_deg + p.degrees_per_stroke, s);
    return p;
}

}  // namespace pnp_feeder
