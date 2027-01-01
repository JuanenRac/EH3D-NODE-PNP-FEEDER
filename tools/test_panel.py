#!/usr/bin/env python3
# =============================================================================
# EH3D-NODE-PNP-FEEDER - tools/test_panel.py
# Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>
# GPL-3.0-or-later - see LICENSE
# =============================================================================
"""The panel of the firmware: the eight languages have the same keys, every text the page asks for exists, names that come from the air are never put in the page as markup, and the set-up
over USB is started by the firmware."""
import json
import re
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
LANGUAGES = ["en", "es", "de", "fr", "it", "ja", "zh", "pt"]


def read(name: str) -> str:
    return (ROOT / name).read_text(encoding="utf-8")


def texts() -> dict:
    return {m.group(1): json.loads(m.group(2)) for m in re.finditer(r"^  (\w\w): (\{.*\}),$", read("panel/text.js"), re.M)}


class Panel(unittest.TestCase):
    def test_the_eight_languages_have_the_same_keys_and_no_empty_text(self):
        table = texts()
        self.assertEqual(sorted(table), sorted(LANGUAGES))
        for language in LANGUAGES:
            self.assertEqual(set(table[language]), set(table["en"]), language)
            self.assertTrue(all(v.strip() for v in table[language].values()), language)

    def test_every_text_the_page_asks_for_exists(self):
        app = read("panel/app.js")
        keys = set(texts()["en"])
        asked = set(re.findall(r"\bt\('([a-z_]+)'\)", app))
        pages = re.search(r"const PAGES = \{(.*)\};", app).group(1)
        asked |= {"nav_" + name for name in re.findall(r"(\w+):", pages)}
        self.assertEqual(asked - keys, set())

    def test_nothing_is_put_in_the_page_as_markup(self):
        self.assertIsNone(re.search(r"innerHTML|outerHTML|insertAdjacentHTML|document\.write|eval\(", read("panel/app.js")))

    def test_the_firmware_starts_the_set_up_over_usb_and_the_panel(self):
        main = read("main/app_main.cpp")
        self.assertIn("eh3d::improv_serial::start()", main)
        self.assertIn("eh3d::web::start(settings)", main)

    def test_every_source_of_the_firmware_is_in_the_build(self):
        build = read("main/CMakeLists.txt")
        for source in sorted((ROOT / "main").glob("*.cpp")):
            self.assertIn('"' + source.name + '"', build)

    def test_only_the_machine_part_configures_outputs_and_it_is_off_at_the_start(self):
        self.assertIn("bool enabled = false;", read("core/node_config.hpp"))
        self.assertIn("if (!settings.machine.enabled)", read("main/machine_board.cpp"))
        for source in sorted((ROOT / "main").glob("*.cpp")):
            if source.name not in ("board_ethernet.cpp", "machine_board.cpp"):
                self.assertIsNone(re.search(r"gpio_set_level|GPIO_MODE_OUTPUT|ledc_|mcpwm_|rmt_new", source.read_text(encoding="utf-8")), source.name)

    def test_the_proposed_pins_are_the_same_in_the_eight_guides_and_free_on_both_boards(self):
        reserved = {0, 3, 19, 20, 43, 44, 45, 46, 48} | set(range(9, 15)) | set(range(22, 38))
        guides = sorted((ROOT / "docs").glob("WIRING_AND_FLASHING*.md"))
        self.assertEqual(len(guides), 8)
        pins = [re.findall(r"(?m)^\| [^|]+ \| (\d+(?: / \d+)*) \|$", g.read_text(encoding="utf-8")) for g in guides]
        self.assertTrue(pins[0])
        self.assertTrue(all(p == pins[0] for p in pins))
        numbers = [int(n) for cell in pins[0] for n in cell.split(" / ")]
        self.assertEqual(len(numbers), len(set(numbers)))
        self.assertEqual(set(numbers) & reserved, set())

    def test_the_secrets_leave_the_node_only_with_the_password(self):
        web = read("main/web_server.cpp")
        self.assertNotIn("get_config_export", web)
        self.assertIn('if (route == "config/export") return post_config_export(r);', web)
        body = web[web.index("esp_err_t post_config_export("):]
        body = body[:body.index("\n}\n")]
        self.assertIn("require(r, who, true, true)", body)
        self.assertLess(body.index("store::user_verify("), body.index("config_export_json()"))

    def test_the_panel_exports_the_settings_and_loading_a_file_saves_nothing(self):
        app = read("panel/app.js")
        self.assertIn("api('POST', 'config/export', { password: password.value })", app)
        self.assertIn("cards.push(backupCard());", app)
        card = app[app.index("async function readConfig("):]
        card = card[:card.index("async function networkPage(")]
        self.assertNotIn("'PUT'", card)

    def test_a_set_up_that_is_not_stored_is_not_answered_as_done(self):
        self.assertIn('if (!store::save_settings(s)) return send_error(r, 500, "storage");', read("main/web_server.cpp"))


if __name__ == "__main__":
    unittest.main()
