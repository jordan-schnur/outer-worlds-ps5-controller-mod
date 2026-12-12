import importlib.util
import json
import os
import shutil
import subprocess
import sys
import tempfile
import unittest

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.abspath(os.path.join(HERE, "..", ".."))
spec = importlib.util.spec_from_file_location("data_to_lua", os.path.join(HERE, "..", "data-to-lua.py"))
d2l = importlib.util.module_from_spec(spec)
spec.loader.exec_module(d2l)


def fixture(name):
    with open(os.path.join(HERE, "fixtures", name), encoding="utf-8") as f:
        return json.load(f)


class TriggerTests(unittest.TestCase):
    def check(self, t):
        self.assertEqual(sorted(t["common"]), [1, 2, 4])  # Melee, Automatic, Charge
        auto = t["common"][2]["MainFireProfile"]
        self.assertEqual((auto["ProfileType"], auto["WeaponStartPos"], auto["WeaponEndPos"], auto["WeaponStrength"]), (4, 3, 7, 5))
        self.assertEqual((auto["VibrationPosition"], auto["VibrationAmplitude"], auto["VibrationFrequency"]), (2, 3, 33))
        self.assertEqual(t["common"][1]["MainFireProfile"]["ProfileType"], 2)
        self.assertEqual(t["common"][1]["MainFireProfile"]["FeedbackPosition"], 5)
        charge = t["common"][4]
        self.assertEqual(charge["MainFireProfile"]["MultiPosFBStrengths"], [0, 1, 2, 3, 4, 5, 6, 7, 8, 8])
        self.assertEqual(charge["MainFireProfile"]["Priority"], 2)
        self.assertEqual(charge["AlternativeFireProfile"]["ProfileType"], 1)
        self.assertEqual(charge["AlternativeFireProfile"]["SlopeEndStrength"], 7)
        self.assertEqual(len(t["custom"]), 1)
        c = t["custom"][0]
        self.assertEqual((c["StringTableID"], c["StringID"]), (9, 1234))
        self.assertEqual(c["MainFireProfile"]["WeaponStrength"], 7)
        self.assertNotIn("StringTableName", c)

    def test_pair_arrays_and_prefixed_enums(self):
        t = d2l.convert_triggers(fixture("triggers_pairs.json"))
        self.check(t)
        # zones come from the indexed property names, in order
        self.assertEqual(t["common"][2]["MainFireProfile"]["MultiPosFBStrengths"], [0] * 10)

    def test_object_maps_bare_names_numbers_and_lists(self):
        t = d2l.convert_triggers(fixture("triggers_object.json"))
        self.check(t)
        # a profile with fields left out reads them as 0
        self.assertEqual(t["common"][2]["MainFireProfile"]["SlopeStartPos"], 0)
        self.assertEqual(t["common"][2]["AlternativeFireProfile"], None)

    def test_both_shapes_agree(self):
        a = d2l.convert_triggers(fixture("triggers_pairs.json"))
        b = d2l.convert_triggers(fixture("triggers_object.json"))
        self.assertEqual(a["custom"][0]["MainFireProfile"]["WeaponStartPos"], b["custom"][0]["MainFireProfile"]["WeaponStartPos"])
        self.assertEqual(a["common"][4]["MainFireProfile"]["MultiPosFBStrengths"], b["common"][4]["MainFireProfile"]["MultiPosFBStrengths"])

    def test_zones_in_index_order(self):
        doc = fixture("triggers_pairs.json")
        props = doc[0]["Properties"]["CommonWeaponTriggerProfiles"][0]["Value"]["MainFireProfile"]
        for i in range(10):
            props["MultiPosVibeAmplitudes" if i == 0 else "MultiPosVibeAmplitudes[%d]" % i] = {"Value": i + 1}
        t = d2l.convert_triggers(doc)
        self.assertEqual(t["common"][2]["MainFireProfile"]["MultiPosVibeAmplitudes"], list(range(1, 11)))

    def test_enum_forms(self):
        for v in ("EAdaptiveTriggerMode::Burst", "Burst", 3, "3", "Burst (3)"):
            self.assertEqual(d2l.to_enum(v, d2l.TRIGGER_MODES, "EAdaptiveTriggerMode", "k"), 3, repr(v))

    def test_errors_name_the_field(self):
        doc = fixture("triggers_pairs.json")
        doc[0]["Properties"]["CommonWeaponTriggerProfiles"][0]["Value"]["MainFireProfile"]["ProfileType"] = "EAdaptiveTriggerProfileType::Banana"
        with self.assertRaises(d2l.ConvError) as cm:
            d2l.convert_triggers(doc)
        self.assertIn("CommonWeaponTriggerProfiles[2].MainFireProfile.ProfileType", str(cm.exception))
        self.assertIn("Banana", str(cm.exception))

        doc = fixture("triggers_pairs.json")
        doc[0]["Properties"]["CommonWeaponTriggerProfiles"][0]["Key"] = "EAdaptiveTriggerMode::Nope"
        with self.assertRaises(d2l.ConvError) as cm:
            d2l.convert_triggers(doc)
        self.assertIn("CommonWeaponTriggerProfiles key", str(cm.exception))

        doc = fixture("triggers_pairs.json")
        doc[0]["Properties"]["CommonWeaponTriggerProfiles"][0]["Value"]["MainFireProfile"]["WeaponStrength"] = 1.5
        with self.assertRaises(d2l.ConvError) as cm:
            d2l.convert_triggers(doc)
        self.assertIn("WeaponStrength", str(cm.exception))

        doc = fixture("triggers_pairs.json")
        doc[0]["Properties"]["CustomWeaponTriggerProfiles"][0]["Key"] = {"Something": 1}
        with self.assertRaises(d2l.ConvError) as cm:
            d2l.convert_triggers(doc)
        self.assertIn("CustomWeaponTriggerProfiles[0].Key", str(cm.exception))

        doc = fixture("triggers_pairs.json")
        doc[0]["Properties"]["CommonWeaponTriggerProfiles"] = [{"NotKey": 1}]
        with self.assertRaises(d2l.ConvError) as cm:
            d2l.convert_triggers(doc)
        self.assertIn("CommonWeaponTriggerProfiles[0]", str(cm.exception))

        with self.assertRaises(d2l.ConvError) as cm:
            d2l.convert_triggers([{"Type": "Other", "Properties": {"Unrelated": 1}}])
        self.assertIn("CommonWeaponTriggerProfiles", str(cm.exception))

    def test_export_found_by_property_when_the_type_differs(self):
        doc = fixture("triggers_pairs.json")
        doc[0]["Type"] = "SomethingElse"
        self.assertEqual(len(d2l.convert_triggers(doc)["custom"]), 1)


class LightBarTests(unittest.TestCase):
    def test_pairs(self):
        lb = d2l.convert_lightbar(fixture("lightbar_pairs.json"))
        self.assertNotIn("DefaultColour", lb)  # the class default is not recorded in the file
        self.assertEqual(sorted(lb["LightBarStates"]), [1, 2, 4])
        self.assertEqual(lb["LightBarStates"][2], {"PresentationEffect": 1, "ColorCycleDuration": 2.0, "BaseColour": {"R": 100, "G": 110, "B": 120}, "SecondaryColour": {"R": 0, "G": 0, "B": 0}})
        self.assertEqual(lb["LightBarStates"][1]["PresentationEffect"], 2)
        self.assertEqual(lb["LightBarStates"][4]["PresentationEffect"], 0)
        self.assertEqual(lb["DamageLightBarData"], {0: {"R": 200, "G": 10, "B": 20}, 5: {"R": 10, "G": 200, "B": 250}})

    def test_object_form_hex_and_missing_fields(self):
        lb = d2l.convert_lightbar(fixture("lightbar_object.json"))
        self.assertEqual(lb["DefaultColour"], {"R": 10, "G": 20, "B": 30})
        self.assertEqual(lb["LightBarStates"][4]["BaseColour"], {"R": 1, "G": 2, "B": 3})
        self.assertNotIn("BaseColour", lb["LightBarStates"][1])
        self.assertEqual(lb["DamageLightBarData"][0], {"R": 200, "G": 10, "B": 20})
        self.assertEqual(lb["DamageLightBarData"][5], {"R": 10, "G": 200, "B": 250})

    def test_errors(self):
        doc = fixture("lightbar_pairs.json")
        doc[0]["Properties"]["LightBarStates"][0]["Value"]["BaseColour"]["R"] = 300
        with self.assertRaises(d2l.ConvError) as cm:
            d2l.convert_lightbar(doc)
        self.assertIn("LightBarStates[1].BaseColour.R", str(cm.exception))
        doc = fixture("lightbar_pairs.json")
        doc[0]["Properties"]["LightBarStates"][0]["Value"]["BaseColour"] = {"R": 0.5, "G": 0.25, "B": 0.1}
        with self.assertRaises(d2l.ConvError) as cm:
            d2l.convert_lightbar(doc)
        self.assertIn("linear colour", str(cm.exception))
        doc = fixture("lightbar_pairs.json")
        doc[0]["Properties"]["LightBarStates"][0]["Value"]["PresentationEffect"] = "ELightBarEffectType::Strobe"
        with self.assertRaises(d2l.ConvError) as cm:
            d2l.convert_lightbar(doc)
        self.assertIn("PresentationEffect", str(cm.exception))
        doc = fixture("lightbar_pairs.json")
        doc[0]["Properties"]["DamageLightBarData"][0]["Value"] = {"Hex": "zz"}
        with self.assertRaises(d2l.ConvError) as cm:
            d2l.convert_lightbar(doc)
        self.assertIn("DamageLightBarData[0].Hex", str(cm.exception))


class OutputTests(unittest.TestCase):
    def run_cli(self, args):
        out = tempfile.mkdtemp()
        self.addCleanup(shutil.rmtree, out, True)
        path = os.path.join(out, "ow2ds_data.lua")
        import contextlib, io
        with contextlib.redirect_stdout(io.StringIO()), contextlib.redirect_stderr(io.StringIO()):
            rc = d2l.main(args + ["-o", path])
        return rc, path

    def test_cli_writes_a_file(self):
        rc, path = self.run_cli(["--triggers", os.path.join(HERE, "fixtures", "triggers_pairs.json"), "--lightbar", os.path.join(HERE, "fixtures", "lightbar_pairs.json")])
        self.assertEqual(rc, 0)
        text = open(path, encoding="utf-8").read()
        self.assertTrue(text.startswith("-- ow2ds_data.lua, generated by"))
        self.assertIn("format = 1", text)
        self.assertIn("StringTableID = 9", text)
        self.assertNotIn("StringTableName", text)

    def test_cli_error_is_a_message_and_a_nonzero_exit(self):
        bad = tempfile.NamedTemporaryFile("w", suffix=".json", delete=False)
        self.addCleanup(os.unlink, bad.name)
        bad.write("{not json")
        bad.close()
        rc, path = self.run_cli(["--triggers", bad.name])
        self.assertEqual(rc, 1)
        self.assertFalse(os.path.exists(path))

    def test_the_object_shaped_fixtures_write_too(self):
        rc, path = self.run_cli(["--triggers", os.path.join(HERE, "fixtures", "triggers_object.json"), "--lightbar", os.path.join(HERE, "fixtures", "lightbar_object.json")])
        self.assertEqual(rc, 0)
        self.assertIn("DefaultColour", open(path, encoding="utf-8").read())

    def test_one_section_alone(self):
        rc, path = self.run_cli(["--lightbar", os.path.join(HERE, "fixtures", "lightbar_pairs.json")])
        self.assertEqual(rc, 0)
        text = open(path, encoding="utf-8").read()
        self.assertNotIn("triggers", text.split("return", 1)[1])

    @unittest.skipUnless(shutil.which("lua"), "no lua on PATH")
    def test_the_lua_loader_accepts_what_the_converter_writes(self):
        rc, path = self.run_cli(["--triggers", os.path.join(HERE, "fixtures", "triggers_pairs.json"), "--lightbar", os.path.join(HERE, "fixtures", "lightbar_object.json")])
        self.assertEqual(rc, 0)
        scripts = os.path.join(ROOT, "lua", "OW2DualSense", "Scripts")
        code = (
            'package.path = %r .. "/?.lua;" .. package.path\n'
            'local df = require("ow2ds.datafile"); local profile = require("ow2ds.profile")\n'
            'local t, err = df.read(%r); assert(t, err)\n'
            'local errs = df.validate(t); assert(#errs == 0, table.concat(errs, "; "))\n'
            'local d = df.to_data(t)\n'
            'print(profile.to_line("right", d.triggers.common.Charge.main))\n'
            'print(profile.to_line("left", d.triggers.common.Charge.alt))\n'
            'print(profile.to_line("right", d.triggers.common.Automatic.main))\n'
            'print(d.lightbar.default[1], d.lightbar.default[3])\n'
        ) % (scripts, path)
        res = subprocess.run(["lua", "-e", code], capture_output=True, text=True)
        self.assertEqual(res.returncode, 0, res.stderr)
        lines = res.stdout.split("\n")
        self.assertEqual(lines[0], "trigger right multifeedback 0 1 2 3 4 5 6 7 8 8")
        self.assertEqual(lines[1], "trigger left slope 1 8 2 7")
        self.assertEqual(lines[2], "trigger right weapon 3 7 5")
        self.assertEqual(lines[3], "10\t30")


if __name__ == "__main__":
    unittest.main()
