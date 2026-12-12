import importlib.util
import json
import os
import subprocess
import sys
import tempfile
import unittest

HERE = os.path.dirname(os.path.abspath(__file__))
TOOL = os.path.join(HERE, "..", "trigger-feel.py")
spec = importlib.util.spec_from_file_location("trigger_feel", TOOL)
tf = importlib.util.module_from_spec(spec)
spec.loader.exec_module(tf)

FIXTURE = os.path.join(HERE, "fixtures", "weapon_stats_feel.json")


def params():
    return tf.load_json(tf.DEFAULT_PARAMS)


def weapons():
    return tf.load_json(FIXTURE)["weapons"]


def table(p=None):
    rows, skipped = tf.build(weapons(), p or params())
    t, conflicts = tf.by_key(rows, p or params())
    return t, rows, skipped, conflicts


class Pieces(unittest.TestCase):
    def test_curve_is_piecewise_linear_and_flat_past_the_ends(self):
        k = [[0.0, 2], [0.5, 4], [1.0, 8]]
        self.assertEqual(tf.curve(k, 0.0), 2)
        self.assertEqual(tf.curve(k, 0.25), 3)
        self.assertEqual(tf.curve(k, 0.5), 4)
        self.assertEqual(tf.curve(k, 0.75), 6)
        self.assertEqual(tf.curve(k, -1), 2)
        self.assertEqual(tf.curve(k, 2), 8)

    def test_percentile_is_mid_rank(self):
        self.assertEqual(tf.percentile(1, [1, 2, 3, 4]), 0.125)
        self.assertEqual(tf.percentile(4, [1, 2, 3, 4]), 0.875)
        self.assertEqual(tf.percentile(5, [5, 5, 5]), 0.5)
        self.assertIsNone(tf.percentile(None, [1]))

    def test_weighted_skips_missing_and_defaults_to_mid(self):
        self.assertAlmostEqual(tf.weighted({"a": 1.0, "b": None}, {"a": 0.3, "b": 0.7}), 1.0)
        self.assertEqual(tf.weighted({}, {"a": 1}), 0.5)

    def test_rounding_is_half_up(self):
        self.assertEqual(tf.rint(6.5), 7)
        self.assertEqual(tf.rint(4.5), 5)


class Formula(unittest.TestCase):
    def test_heavier_guns_get_firmer_later_breaks_and_bigger_slower_kicks(self):
        t, *_ = table()
        light, mid, heavy = t["9:1"], t["9:2"], t["9:3"]
        self.assertLess(light["strength"], mid["strength"])
        self.assertLess(mid["strength"], heavy["strength"])
        self.assertLessEqual(light["start"], mid["start"])
        self.assertLess(mid["start"], heavy["start"])
        self.assertLess(light["amp"], heavy["amp"])
        self.assertGreater(light["freq"], heavy["freq"])
        self.assertEqual(heavy["end"], heavy["start"] + 2)

    def test_timing_comes_from_the_stats(self):
        t, *_ = table()
        self.assertEqual((t["9:2"]["mode"], t["9:2"]["interval"]), ("automatic", 100))
        burst = t["9:4"]
        self.assertEqual((burst["mode"], burst["count"], burst["interval"]), ("burst", 3, 80))
        charge = t["9:5"]
        self.assertEqual((charge["mode"], charge["charge"], charge["interval"]), ("charge", 1500, 200))

    def test_a_weapon_with_no_stats_is_mid(self):
        t, rows, *_ = table()
        bare = [r for r in rows if r["key"] == "9:6"][0]
        self.assertEqual(bare["heft"], 0.5)
        self.assertEqual((bare["strength"], bare["start"], bare["end"], bare["amp"]), (4, 4, 6, 4))
        self.assertEqual(bare["interval"], 0)

    def test_nonsense_stats_are_ignored(self):
        t, *_ = table()
        strange = t["9:10"]
        self.assertEqual(strange["interval"], 0)  # "fast" and a negative damage are dropped

    def test_melee_strength_follows_the_swing_and_adds_nothing_else(self):
        t, *_ = table()
        knife, hammer = t["9:7"], t["9:8"]
        self.assertEqual(knife["mode"], "melee")
        self.assertLess(knife["strength"], hammer["strength"])
        self.assertLessEqual(hammer["strength"], 4)
        self.assertEqual((knife["amp"], knife["start"], knife["interval"]), (0, 0, 0))

    def test_npc_weapons_are_left_out_of_the_table_and_the_ranges(self):
        t, rows, *_ = table()
        self.assertNotIn("9:9", t)
        self.assertTrue(all(r["cls"] != "Boss_C" for r in rows))

    def test_one_entry_per_name_by_tier_order_and_differences_reported(self):
        t, rows, skipped, conflicts = table()
        self.assertEqual(t["9:2"]["cls"], "Mid_C")
        self.assertEqual(conflicts, ["9:2"])
        self.assertEqual(skipped, 1)  # Base_C: no fire mode, no melee stats

    def test_outputs_stay_inside_the_dll_limits(self):
        p = params()
        p["formula"]["break_strength"] = [[0, -5], [1, 50]]
        p["formula"]["kick_amplitude"] = [[0, 0], [1, 99]]
        p["formula"]["kick_ms"] = [[0, 1], [1, 999]]
        p["formula"]["break_start"] = [[0, 0], [1, 9]]
        t, *_ = table(p)
        for r in t.values():
            if r["mode"] == "melee":
                self.assertLessEqual(r["strength"], 4)
                continue
            self.assertTrue(1 <= r["strength"] <= 8, r)
            self.assertTrue(1 <= r["amp"] <= 6, r)
            self.assertTrue(34 <= r["kick_ms"] <= 100, r)
            self.assertTrue(2 <= r["start"] <= 7 and r["start"] < r["end"] <= 8, r)

    def test_bad_overrides_are_bounded_not_emitted(self):
        p = params()
        p["overrides"] = {"9:1": {"start": 0, "end": 99, "interval": "abc", "mode": "fast", "amp": 9.5}}
        t, *_ = table(p)
        r = t["9:1"]
        self.assertEqual((r["end"], r["interval"], r["mode"], r["amp"]), (0, 0, "semiautomatic", 6))

    def test_nonsense_structure_and_huge_values_do_not_crash(self):
        ws = weapons() + [
            {"flags": "npc", "stats": [], "name": "x"},
            "not a weapon",
            {"family": "Odd", "name": {"string_table_id": -1, "string_id": 5},
             "stats": {"fire_mode": "Automatic", "shot_time": 1e308, "burst_duration": 1e300, "damage": 1e300}},
        ]
        rows, _ = tf.build(ws, params())
        t, _ = tf.by_key(rows, params())
        self.assertNotIn("-1:5", t)
        odd = [r for r in rows if r["family"] == "Odd"][0]
        self.assertEqual(odd["interval"], 0)

    def test_lua_strings_are_plain_ascii(self):
        self.assertEqual(tf.lua_value('Kl\u00e4nge "x"'), '"Kl?nge ?x?"')
        self.assertEqual(tf.lua_value(True), "true")

    def test_overrides_replace_and_are_bounded(self):
        p = params()
        p["overrides"] = {"9:1": {"strength": 8, "amp": 12, "bogus": 1}, "9:404": {"strength": 1}}
        t, *_ = table(p)
        self.assertEqual(t["9:1"]["strength"], 8)
        self.assertEqual(t["9:1"]["amp"], 6)
        self.assertNotIn("bogus", t["9:1"])
        self.assertNotIn("9:404", t)

    def test_the_formula_names_no_game(self):
        with open(TOOL, encoding="utf-8") as f:
            src = f.read()
        for word in ("Outer Worlds", "Arkansas", "shot_time", "recoil_speed_multiplier", "SemiAutomatic"):
            self.assertNotIn(word, src)


    def test_an_inferred_fire_mode_is_used_and_marked(self):
        t, rows, *_ = table()
        self.assertEqual(t["9:2"]["mode"], "automatic")
        self.assertTrue(t["9:2"]["assumed"])
        self.assertFalse(t["9:3"]["assumed"])
        self.assertIn("automatic*", tf.summary(rows))
        self.assertIn("mode_assumed = true", tf.to_lua(t, "g"))

    def test_an_inferred_stat_never_ranks_the_others(self):
        _, rows, *_ = table()
        pop = tf.populations([{"w": w, "in": tf.inputs(w, params()["game"])} for w in tf.eligible(weapons(), params()["game"])])
        self.assertNotIn(50.0, pop["recoil"])
        strange = [r for r in rows if r["key"] == "9:10"][0]
        self.assertGreater(strange["punch"], 0.5)  # its own (inferred) recoil still counts for itself


class Output(unittest.TestCase):
    def test_lua_table_loads_and_carries_every_field(self):
        t, *_ = table()
        text = tf.to_lua(t, "a test game")
        self.assertIn('["9:3"] = { mode = "semiautomatic"', text)
        self.assertIn('["end"] =', text)
        self.assertIn("format = 1", text)

    def test_summary_has_a_row_per_family_and_shape(self):
        _, rows, *_ = table()
        s = tf.summary(rows)
        self.assertIn("Rifles/Burst", s)
        self.assertIn("melee", s)

    def test_cli_build_line_and_rerun_is_identical(self):
        with tempfile.TemporaryDirectory() as d:
            out = os.path.join(d, "feel.lua")
            for _ in range(2):
                r = subprocess.run([sys.executable, "-I", TOOL, "build", "--stats", FIXTURE, "-o", out], capture_output=True, text=True)
                self.assertEqual(r.returncode, 0, r.stderr)
                with open(out, encoding="utf-8") as f:
                    text = f.read()
                if _ == 0:
                    first = text
            self.assertEqual(first, text)
            r = subprocess.run([sys.executable, "-I", TOOL, "line", "--stats", FIXTURE, "--fire-mode", "Automatic",
                                "--shot-interval", "0.1", "--damage", "30", "--recoil", "1.0", "--weight", "3"], capture_output=True, text=True)
            self.assertEqual(r.returncode, 0, r.stderr)
            self.assertIn("ow2ds_tool trigger-feel automatic 100 0 0 ", r.stdout)


if __name__ == "__main__":
    unittest.main()
