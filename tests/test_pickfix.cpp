// =============================================================================
// EH3D-NODE-PNP-FEEDER - tests/test_pickfix.cpp
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>
// GPL-3.0-or-later - see LICENSE
// =============================================================================
// EH3D-NODE-PNP-FEEDER - tests/test_pickfix.cpp: the correction of the pick position of a feeder from the error that the lower camera measures (off by default, a misreading is never
// followed, the correction has a limit and a feeder that reaches it is held for a person), its settings and its example. The camera is not here: the errors are given, from a fixed seed.
#include <cmath>
#include <fstream>
#include <limits>
#include <sstream>
#include <string>

#include "../core/feeder_pickfix.hpp"
#include "check.hpp"

using namespace pnp_feeder;

#ifndef PNP_FEEDER_ROOT
#error "PNP_FEEDER_ROOT must be the folder of the repository"
#endif

namespace {

Settings on() {
    Settings s;
    s.slots = 4;
    s.pick_fix_enabled = true;
    s.pick_fix_gain = 0.5;
    s.pick_fix_max_mm = 0.3;
    s.pick_fix_reject_mm = 1.0;
    return s;
}

bool near(double a, double b) { return std::fabs(a - b) < 1e-9; }

}  // namespace

TEST(the_correction_is_off_by_default_and_changes_nothing) {
    Settings d;
    CHECK(!d.pick_fix_enabled);
    PickFix f(d);
    CHECK(!f.enabled());
    const FixResult r = f.report(1, 0.2, 0.1);
    CHECK(!r.ok && std::string(r.why) == "disabled");
    double x = 0, y = 0;
    f.apply(1, 10.0, 20.0, x, y);
    CHECK(near(x, 10.0) && near(y, 20.0) && f.reports(1) == 0);
}

TEST(a_measured_error_moves_the_pick_by_the_gain_and_the_corrections_add_up) {
    PickFix f(on());
    CHECK(f.report(2, 0.2, -0.1).ok);
    CHECK(near(f.dx(2), 0.1) && near(f.dy(2), -0.05));
    CHECK(f.report(2, 0.2, -0.1).ok);
    CHECK(near(f.dx(2), 0.2) && near(f.dy(2), -0.1) && f.reports(2) == 2);
    double x = 0, y = 0;
    f.apply(2, 100.0, 50.0, x, y);
    CHECK(near(x, 100.2) && near(y, 49.9));
    // the other feeders are not touched
    f.apply(1, 100.0, 50.0, x, y);
    CHECK(near(x, 100.0) && near(y, 50.0));
}

TEST(an_error_larger_than_the_reject_limit_is_a_misreading_and_is_never_followed) {
    PickFix f(on());
    FixResult r = f.report(1, 0.9, 0.9);  // the length is 1.27 mm, over the 1 mm
    CHECK(!r.ok && std::string(r.why) == "rejected");
    CHECK(near(f.dx(1), 0.0) && near(f.dy(1), 0.0) && f.rejected(1) == 1 && !f.held(1));
    // one just inside is followed
    CHECK(f.report(1, 0.6, 0.6).ok);
}

TEST(a_number_that_is_not_a_number_and_a_slot_that_does_not_exist_are_refused) {
    PickFix f(on());
    const double nan = std::numeric_limits<double>::quiet_NaN();
    const double inf = std::numeric_limits<double>::infinity();
    CHECK(std::string(f.report(1, nan, 0.0).why) == "bad_value");
    CHECK(std::string(f.report(1, 0.0, inf).why) == "bad_value");
    CHECK(std::string(f.report(0, 0.1, 0.1).why) == "bad_slot");
    CHECK(std::string(f.report(5, 0.1, 0.1).why) == "bad_slot");
    CHECK(std::string(f.report(-1, 0.1, 0.1).why) == "bad_slot");
    CHECK(near(f.dx(1), 0.0) && near(f.dx(5), 0.0) && !f.held(9));
    double x = 1, y = 1;
    f.apply(9, 5.0, 6.0, x, y);
    CHECK(near(x, 5.0) && near(y, 6.0));
}

TEST(a_feeder_that_reaches_the_limit_is_held_for_a_person_until_it_is_reset) {
    Settings s = on();
    s.pick_fix_gain = 1.0;
    PickFix f(s);
    CHECK(f.report(3, 0.2, 0.0).ok);
    // the next error would take it to 0.5 mm, past the 0.3 mm: it stops at the limit and is held
    const FixResult r = f.report(3, 0.3, 0.0);
    CHECK(!r.ok && std::string(r.why) == "limit");
    CHECK(near(f.dx(3), 0.3) && f.held(3));
    CHECK(std::string(f.report(3, 0.01, 0.0).why) == "needs_person");
    CHECK(near(f.dx(3), 0.3));
    // the negative side has the same limit
    PickFix g(s);
    CHECK(!g.report(1, -0.9, 0.0).ok && near(g.dx(1), -0.3) && g.held(1));
    // a person resets it: the correction is gone and the feeder is free
    f.reset(3);
    CHECK(near(f.dx(3), 0.0) && !f.held(3) && f.reports(3) == 0);
    CHECK(f.report(3, 0.1, 0.0).ok);
    f.reset(99);  // a feeder that does not exist is ignored
}

TEST(errors_from_a_fixed_seed_never_take_the_correction_past_its_limit) {
    Settings s = on();
    s.slots = 8;
    PickFix f(s);
    std::uint32_t seed = 12345;
    auto next = [&seed]() {
        seed = seed * 1664525u + 1013904223u;
        return static_cast<double>(seed >> 8) / 16777216.0;  // 0..1
    };
    for (int i = 0; i < 2000; ++i) {
        const int slot = 1 + static_cast<int>(next() * 8) % 8;
        f.report(slot, (next() - 0.5) * 3.0, (next() - 0.5) * 3.0);
        for (int n = 1; n <= 8; ++n) CHECK(std::fabs(f.dx(n)) <= s.pick_fix_max_mm + 1e-12 && std::fabs(f.dy(n)) <= s.pick_fix_max_mm + 1e-12);
    }
}

TEST(the_settings_of_the_correction_are_read_written_bounded_and_agree) {
    Settings s;
    CHECK(parse_settings("pick_fix_enabled = 1\npick_fix_gain = 0.8\npick_fix_max_mm = 0.5\npick_fix_reject_mm = 2\n", s).empty());
    CHECK(s.pick_fix_enabled && near(s.pick_fix_gain, 0.8) && near(s.pick_fix_max_mm, 0.5) && near(s.pick_fix_reject_mm, 2.0));
    Settings back;
    CHECK(parse_settings(settings_text(s), back).empty());
    CHECK(back.pick_fix_enabled && near(back.pick_fix_gain, 0.8) && near(back.pick_fix_max_mm, 0.5) && near(back.pick_fix_reject_mm, 2.0));
    for (const char* line : {"pick_fix_enabled = maybe", "pick_fix_gain = 0.05", "pick_fix_gain = 1.5", "pick_fix_max_mm = 0.01", "pick_fix_max_mm = 2.5", "pick_fix_reject_mm = 0.05",
                             "pick_fix_reject_mm = 5.5"}) {
        Settings t;
        CHECK(!parse_settings(std::string(line) + "\n", t).empty());
        CHECK(settings_text(t) == settings_text(Settings()));  // the default stays
    }
    // a limit of the correction above the limit of a misreading disagrees: both go back to the defaults
    Settings bad;
    CHECK(!parse_settings("pick_fix_max_mm = 1.5\npick_fix_reject_mm = 1\n", bad).empty());
    CHECK(near(bad.pick_fix_max_mm, 0.3) && near(bad.pick_fix_reject_mm, 1.0));
}

TEST(the_example_file_names_every_key_of_the_correction_and_leaves_it_off) {
    std::ifstream in(std::string(PNP_FEEDER_ROOT) + "/feeder.cfg.example", std::ios::binary);
    std::ostringstream all;
    all << in.rdbuf();
    const std::string text = all.str();
    for (const char* key : {"pick_fix_enabled", "pick_fix_gain", "pick_fix_max_mm", "pick_fix_reject_mm"}) CHECK(text.find(std::string(key) + " = ") != std::string::npos);
    Settings s;
    CHECK(parse_settings(text, s).empty());
    CHECK(!s.pick_fix_enabled);
}

int main() { return check::run_all("pickfix"); }
