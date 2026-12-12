"""Tests for tools/weapon-stats.py against invented asset JSON (no game data)."""
import importlib.util
import json
import os
import tempfile
import unittest

HERE = os.path.dirname(os.path.abspath(__file__))
spec = importlib.util.spec_from_file_location("weapon_stats", os.path.join(HERE, "..", "weapon-stats.py"))
ws = importlib.util.module_from_spec(spec)
spec.loader.exec_module(ws)

PKG = "/Game/Fake/WEAP/Class_RF/Std/Base/"
def bgc(name, pkg, super_):
    return {"Type": "BlueprintGeneratedClass", "Name": name, "Package": pkg,
            "Super": {"ObjectName": "BlueprintGeneratedClass'%s'" % super_, "ObjectPath": "/x.1"}}


FIELD_MAP = {
    "extract": {"patterns": []},
    "weapon": {"type_regex": "^Weapon_.*_C$", "family_regex": "/WEAP/(Class_[^/]+/[^/]+)/", "tier_regex": "/(Base|Modded)/[^/]+$",
               "flags": {"npc": "_NPC"}},
    "name": {"path": "Name", "default_table": 2},
    "sources": {
        "weapon": {"kind": "weapon"},
        "primary_mode": {"kind": "ref", "from": "weapon", "path": "PrimaryMode"},
        "ammo_pool": {"kind": "ref", "from": "weapon", "path": "AmmoPool"},
        "recoil": {"kind": "follow", "from": "primary_mode", "path": "Recoil"},
    },
    "stats": {
        "weight": {"source": "weapon", "path": "Weight"},
        "mode_class": {"source": "primary_mode", "meta": "type"},
        "fire_mode": {"source": "primary_mode", "path": "FireMode", "transform": "enum"},
        "shot_time": {"source": "primary_mode", "path": "ShotTime"},
        "damage": {"source": "primary_mode", "path": "DamageDescription.BaseDamage"},
        "damage_type": {"source": "primary_mode", "path": "DamageDescription.DamageType", "transform": "refname"},
        "mag": {"source": "ammo_pool", "path": "PoolSize"},
        "kick": {"source": "recoil", "path": "SpeedMultiplier"},
        "levels": {"source": "primary_mode", "path": "ChargeLevels#"},
        "delivery": {"source": "primary_mode", "label_if_present": [["hitscan", "InstantHitData.AssetPathName"]], "else": "none"},
        "rps": {"derive": "div", "a": 1, "b": "shot_time"},
        "dps": {"derive": "mul", "a": "damage", "b": "rps"},
    },
    "assumed_defaults": {"fire_mode": {"value": "Automatic", "when": {"mode_class": "^FireMode_"}, "why": "test"}},
}


def parent_assets():
    p = PKG
    return [
        bgc("Weapon_Parent_C", p + "Weapon_Parent", "Weapon"),
        {"Type": "FireMode_Gun_C", "Name": "FireMode_Gun_C_0", "Outer": {"ObjectPath": p + "Weapon_Parent.9"},
         "Properties": {"FireMode": "EFireMode::Burst", "ShotTime": 0.2, "ChargeLevels": [{}, {}, {}],
                        "DamageDescription": {"BaseDamage": 10.0, "DamageType": {"ObjectName": "BlueprintGeneratedClass'Fire_DamageType_C'", "ObjectPath": "/d.0"}},
                        "InstantHitData": {"AssetPathName": "/Game/Fake/Hit.Hit"},
                        "Recoil": {"ObjectName": "RecoilData'Recoil_A'", "ObjectPath": "/Game/Fake/Recoil_A.0"}}},
        {"Type": "StandardAmmoPool", "Name": "AmmoPool_0", "Outer": {"ObjectPath": p + "Weapon_Parent.9"}, "Properties": {"PoolSize": 30}},
        {"Type": "Weapon_Parent_C", "Name": "Default__Weapon_Parent_C", "Package": p + "Weapon_Parent",
         "Properties": {"Weight": 3.0, "Name": {"StringID": 77},
                        "PrimaryMode": {"ObjectName": "FireMode_Gun_C'Default__Weapon_Parent_C:FireMode_Gun_C_0'", "ObjectPath": p + "Weapon_Parent.2"},
                        "AmmoPool": {"ObjectName": "StandardAmmoPool'Default__Weapon_Parent_C:AmmoPool_0'", "ObjectPath": p + "Weapon_Parent.3"}}},
    ]


def child_assets():
    p = "/Game/Fake/WEAP/Class_RF/Std/Modded/"
    return [
        bgc("Weapon_Child_C", p + "Weapon_Child", "Weapon_Parent_C"),
        # The child overrides only ShotTime on its own mode subobject; everything else comes from the parent.
        {"Type": "FireMode_Gun_C", "Name": "FireMode_Gun_C_0", "Outer": {"ObjectPath": p + "Weapon_Child.9"},
         "Properties": {"ShotTime": 0.1}},
        {"Type": "Weapon_Child_C", "Name": "Default__Weapon_Child_C", "Package": p + "Weapon_Child",
         "Properties": {"PrimaryMode": {"ObjectName": "FireMode_Gun_C'Default__Weapon_Child_C:FireMode_Gun_C_0'", "ObjectPath": p + "Weapon_Child.2"}}},
    ]


def class_default_assets():
    return [
        {"Type": "FireMode_Gun_C", "Name": "Default__FireMode_Gun_C", "Package": "/Game/Fake/FireMode_Gun",
         "Properties": {"ShotTime": 9.0, "ReChamberTime": 1.5}},
        {"Type": "RecoilData", "Name": "Recoil_A", "Package": "/Game/Fake/Recoil_A", "Properties": {"SpeedMultiplier": 0.6}},
    ]


def write_assets(tmp, groups):
    for i, g in enumerate(groups):
        with open(os.path.join(tmp, "a%d.json" % i), "w") as f:
            json.dump(g, f)


class WeaponStatsTest(unittest.TestCase):
    def build(self, *groups, fmap=FIELD_MAP):
        with tempfile.TemporaryDirectory() as tmp:
            write_assets(tmp, groups)
            return {w["class"]: w for w in ws.build(tmp, fmap)}

    def test_parent_weapon_values_and_provenance(self):
        w = self.build(parent_assets(), class_default_assets())["Weapon_Parent_C"]
        s = w["stats"]
        self.assertEqual(s["shot_time"]["value"], 0.2)
        self.assertEqual(s["fire_mode"]["value"], "Burst")
        self.assertEqual(s["damage"]["value"], 10.0)
        self.assertEqual(s["damage_type"]["value"], "Fire_DamageType_C")
        self.assertEqual(s["mag"]["value"], 30)
        self.assertEqual(s["levels"]["value"], 3)
        self.assertEqual(s["delivery"]["value"], "hitscan")
        self.assertEqual(s["mode_class"]["value"], "FireMode_Gun_C")
        self.assertEqual(s["shot_time"]["source"]["member"], "ShotTime")
        self.assertTrue(s["shot_time"]["source"]["asset"].endswith("Weapon_Parent"))
        self.assertEqual(w["name"], {"string_table_id": 2, "string_id": 77})
        self.assertEqual(w["family"], "Class_RF/Std")
        self.assertEqual(w["tier"], "Base")
        self.assertFalse(w["flags"]["npc"])

    def test_child_overrides_one_member_and_inherits_the_rest(self):
        w = self.build(parent_assets(), child_assets(), class_default_assets())["Weapon_Child_C"]
        s = w["stats"]
        self.assertEqual(s["shot_time"]["value"], 0.1)
        self.assertTrue(s["shot_time"]["source"]["asset"].endswith("Weapon_Child"))
        self.assertEqual(s["damage"]["value"], 10.0)
        self.assertTrue(s["damage"]["source"]["asset"].endswith("Weapon_Parent"))
        self.assertEqual(s["mag"]["value"], 30)
        self.assertEqual(s["weight"]["value"], 3.0)
        self.assertEqual(w["name"]["string_id"], 77)

    def test_follows_references_into_other_assets(self):
        w = self.build(parent_assets(), class_default_assets())["Weapon_Parent_C"]
        self.assertEqual(w["stats"]["kick"]["value"], 0.6)
        self.assertEqual(w["stats"]["kick"]["source"]["asset"], "/Game/Fake/Recoil_A")

    def test_class_defaults_fill_what_the_subobject_omits_and_do_not_override_it(self):
        w = self.build(parent_assets(), class_default_assets())["Weapon_Parent_C"]
        self.assertEqual(w["stats"]["shot_time"]["value"], 0.2)  # subobject wins over the class default of 9.0
        fmap = json.loads(json.dumps(FIELD_MAP))
        fmap["stats"]["rechamber"] = {"source": "primary_mode", "path": "ReChamberTime"}
        w = self.build(parent_assets(), class_default_assets(), fmap=fmap)["Weapon_Parent_C"]
        self.assertEqual(w["stats"]["rechamber"]["value"], 1.5)
        self.assertEqual(w["stats"]["rechamber"]["source"]["object"], "Default__FireMode_Gun_C")

    def test_missing_member_is_null_and_derived_stats_follow(self):
        assets = parent_assets()
        for e in assets:
            if e["Name"] == "FireMode_Gun_C_0":
                del e["Properties"]["ShotTime"]
        w = self.build(assets)["Weapon_Parent_C"]
        self.assertIsNone(w["stats"]["shot_time"]["value"])
        self.assertIsNone(w["stats"]["rps"]["value"])
        self.assertIsNone(w["stats"]["dps"]["value"])
        w = self.build(parent_assets())["Weapon_Parent_C"]
        self.assertAlmostEqual(w["stats"]["rps"]["value"], 5.0)
        self.assertAlmostEqual(w["stats"]["dps"]["value"], 50.0)

    def test_assumed_default_only_when_null_and_marked(self):
        assets = parent_assets()
        for e in assets:
            if e["Name"] == "FireMode_Gun_C_0":
                del e["Properties"]["FireMode"]
        w = self.build(assets)["Weapon_Parent_C"]
        self.assertEqual(w["stats"]["fire_mode"]["value"], "Automatic")
        self.assertTrue(w["stats"]["fire_mode"]["source"]["assumed_default"])
        w = self.build(parent_assets())["Weapon_Parent_C"]
        self.assertEqual(w["stats"]["fire_mode"]["value"], "Burst")
        self.assertNotIn("assumed_default", w["stats"]["fire_mode"]["source"])

    def test_npc_flag_and_non_weapons_ignored(self):
        npc = [{"Type": "Weapon_Foe_NPC_C", "Name": "Default__Weapon_Foe_NPC_C", "Package": "/Game/Fake/WEAP/Class_RF/Std/NPC/Weapon_Foe_NPC", "Properties": {}},
               {"Type": "Other_C", "Name": "Default__Other_C", "Package": "/Game/Fake/Other", "Properties": {}}]
        got = self.build(parent_assets(), npc)
        self.assertTrue(got["Weapon_Foe_NPC_C"]["flags"]["npc"])
        self.assertNotIn("Other_C", got)

    def test_parent_cycle_terminates(self):
        a = [bgc("Weapon_A_C", "/Game/Fake/WEAP/Class_RF/Std/Base/A", "Weapon_B_C"), bgc("Weapon_B_C", "/Game/Fake/WEAP/Class_RF/Std/Base/B", "Weapon_A_C"),
             {"Type": "Weapon_A_C", "Name": "Default__Weapon_A_C", "Package": "/Game/Fake/WEAP/Class_RF/Std/Base/A", "Properties": {"Weight": 1.0}},
             {"Type": "Weapon_B_C", "Name": "Default__Weapon_B_C", "Package": "/Game/Fake/WEAP/Class_RF/Std/Base/B", "Properties": {}}]
        self.assertEqual(self.build(a)["Weapon_A_C"]["stats"]["weight"]["value"], 1.0)

    def test_walk_paths(self):
        p = {"a": {"b": [1, {"c": 5}]}}
        self.assertEqual(ws.walk(p, "a.b[1].c"), 5)
        self.assertEqual(ws.walk(p, "a.b#"), 2)
        self.assertIs(ws.walk(p, "a.x"), ws.MISSING)
        self.assertIs(ws.walk(p, "a.b[7]"), ws.MISSING)

    def test_summary_statistics_and_exclusions(self):
        def w(fam, v, npc=False):
            return {"family": fam, "flags": {"npc": npc}, "stats": {"x": {"value": v}}}
        table = [w("F1", 1), w("F1", 3), w("F2", 10), w("F2", 99, npc=True), w("F2", None)]
        s = ws.summarise(table, {"stats": {"x": {}}})
        self.assertEqual(s["weapons"], 4)
        self.assertEqual(s["overall"]["x"], {"n": 3, "of": 4, "min": 1, "median": 3, "max": 10})
        self.assertEqual(s["by_family"]["x"]["F1"], {"n": 2, "min": 1, "max": 3})
        md = ws.markdown(s, ["x"])
        self.assertIn("| `x` | 3 of 4 | 1 | 3 | 10 |", md)
        self.assertIn("| `F1` | 1 to 3 |", md)

    def test_real_field_map_is_well_formed(self):
        fmap = ws.load_map()
        names = set(fmap["stats"])
        for stat, spec in fmap["stats"].items():
            if "derive" in spec:
                for k in ("a", "b"):
                    if isinstance(spec[k], str):
                        self.assertIn(spec[k], names)
            else:
                self.assertIn(spec["source"], fmap["sources"], stat)
        for name, spec in fmap["sources"].items():
            if spec["kind"] != "weapon":
                self.assertIn(spec["from"], fmap["sources"], name)


if __name__ == "__main__":
    unittest.main()
