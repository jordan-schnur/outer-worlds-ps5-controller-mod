"""Tests for tools/menu-pak.py on hand-written assets shaped like UAssetAPI's JSON. No game data."""
import copy
import importlib.util
import json
import os
import re
import unittest

HERE = os.path.dirname(os.path.abspath(__file__))
TOOL = os.path.join(HERE, "..", "menu-pak.py")
spec = importlib.util.spec_from_file_location("menu_pak", TOOL)
mp = importlib.util.module_from_spec(spec)
spec.loader.exec_module(mp)

LUA_ROWS = os.path.join(HERE, "..", "..", "lua", "OW2DualSense", "Scripts", "ow2ds", "menu_rows.lua")

T = "UAssetAPI.PropertyTypes."


def imp(name, outer, cls_pkg, cls):
    return {"$type": "UAssetAPI.Import, UAssetAPI", "ObjectName": name, "OuterIndex": outer,
            "ClassPackage": cls_pkg, "ClassName": cls, "PackageName": None, "bImportOptional": False}


def prop(kind, name, value, **extra):
    p = {"$type": T + kind + ", UAssetAPI", "Name": name, "ArrayIndex": 0, "IsZero": False, "Value": value}
    p.update(extra)
    return p


def locstring(name, table, sid):
    return prop("Structs.StructPropertyData", name,
                [prop("Objects.IntPropertyData", "StringTableID", table), prop("Objects.IntPropertyData", "StringID", sid)],
                StructType="LocString")


def export(name, data, cbs=None):
    return {"$type": "UAssetAPI.ExportTypes.NormalExport, UAssetAPI", "ObjectName": name, "Data": data,
            "ClassIndex": -1, "OuterIndex": 0, "SerialSize": 99, "SerialOffset": 1234,
            "CreateBeforeSerializationDependencies": cbs or [], "SerializationBeforeCreateDependencies": [-1, -2]}


def template():
    """A boolean setting asset like the game's own ones."""
    path = "/Game/Settings/Sample/SampleToggle"
    return {
        "NameMap": ["OEIUserSetting.Sample.Toggle", "SampleToggle", path, "/Script/CoreUObject", "Package",
                    "/Script/OEISettings", "Class", "OEIBooleanSetting", "Default__OEIBooleanSetting"],
        "FolderName": path,
        "Imports": [imp("OEIBooleanSetting", -2, "/Script/CoreUObject", "Class"),
                    imp("/Script/OEISettings", 0, "/Script/CoreUObject", "Package")],
        "Exports": [export("SampleToggle", [
            prop("Objects.BoolPropertyData", "bDefaultValue", True),
            locstring("DisplayName", 1, 100),
            locstring("Description", 1, 101),
            prop("Structs.StructPropertyData", "SettingTag",
                 [prop("Objects.NamePropertyData", "TagName", "OEIUserSetting.Sample.Toggle")], StructType="GameplayTag"),
        ])],
    }


def collection():
    """The collection asset that registers every setting asset."""
    return {
        "NameMap": ["Defaults", "/Script/OEISettings", "OEIBooleanSetting", "/Script/CoreUObject", "Package", "A", "/Game/S/A"],
        "Imports": [imp("OEISettingsCollectionAsset", -2, "/Script/CoreUObject", "Class"),
                    imp("/Script/OEISettings", 0, "/Script/CoreUObject", "Package"),
                    imp("A", -4, "/Script/OEISettings", "OEIBooleanSetting"),
                    imp("/Game/S/A", 0, "/Script/CoreUObject", "Package")],
        "Exports": [export("Defaults", [
            prop("Objects.ArrayPropertyData", "SettingAssets", [prop("Objects.ObjectPropertyData", "0", -3)],
                 ArrayType="ObjectProperty")], cbs=[-3])],
    }


def enum(name, enum_type, value, zero=False):
    return prop("Objects.EnumPropertyData", name, value, EnumType=enum_type, InnerType="ByteProperty", IsZero=zero)


def item(index, kind, user, asset):
    return prop("Structs.StructPropertyData", str(index), [
        prop("Structs.StructPropertyData", "SettingToBuild", [
            enum("SettingType", "ECombinedSettingType", kind, zero=kind == "Default"),
            enum("UserSettingToBuild", "ESetting", user, zero=user == "Invalid"),
            prop("Objects.ObjectPropertyData", "SettingAssetToBuild", asset, IsZero=asset == 0),
            enum("SpecialButton", "ESpecialSettingButton", "None", zero=True),
        ], StructType="SettingToBuild"),
        prop("Objects.ArrayPropertyData", "DependentSettings", [], ArrayType="StructProperty"),
    ], StructType="SettingItemToBuild")


def group(index, items, titled=False):
    """A menu group; `titled` gives it a title of its own, as the game's Controls "General" group has."""
    head = [prop("Objects.BoolPropertyData", "bUseSubcategoryEnum", False)]
    if titled:
        head += [enum("SubcategoryEnum", "ESettingSubcategory", "Invalid", zero=True),
                 prop("Structs.StructPropertyData", "OverrideSubcategoryDefinition",
                      [locstring("Name", 1, 45), locstring("Description", 1, 45)], StructType="SubcategoryDescription")]
    return prop("Structs.StructPropertyData", str(index), head + [
        prop("Objects.ArrayPropertyData", "SettingItemsInGroup", items, ArrayType="StructProperty"),
    ], StructType="CombinedSettingGroup")


def settings_list():
    """The menu list: two categories, the second holding the controller group."""
    return {
        "NameMap": ["List", "/Script/OEISettings", "OEIBooleanSetting", "/Script/CoreUObject", "Package", "A", "/Game/S/A",
                    "SubsystemAsset", "Default", "Invalid", "EnableLightbar"],
        "Imports": [imp("OwSettingsList", -2, "/Script/CoreUObject", "Class"),
                    imp("/Script/Ow", 0, "/Script/CoreUObject", "Package"),
                    imp("A", -4, "/Script/OEISettings", "OEIBooleanSetting"),
                    imp("/Game/S/A", 0, "/Script/CoreUObject", "Package")],
        "Exports": [export("List", [prop("Objects.ArrayPropertyData", "CombinedSettingsList", [
            prop("Structs.StructPropertyData", "0", [
                enum("SettingCategory", "ESettingCategory", "Audio"),
                prop("Objects.ArrayPropertyData", "SubcategoryGroups", [group(0, [item(0, "Default", "Volume", 0)])],
                     ArrayType="StructProperty")]),
            prop("Structs.StructPropertyData", "1", [
                enum("SettingCategory", "ESettingCategory", "Control"),
                prop("Objects.ArrayPropertyData", "SubcategoryGroups", [
                    group(0, [item(0, "SubsystemAsset", "Invalid", -3)], titled=True),
                    group(1, [item(0, "Default", "ControllerRumble", 0), item(1, "Default", "EnableAdaptiveTriggers", 0),
                              item(2, "Default", "EnableLightbar", 0), item(3, "Default", "AutoSprint", 0)]),
                ], ArrayType="StructProperty")]),
        ], ArrayType="StructProperty")], cbs=[-3])],
    }


ROW = {"id": "triggers.enabled", "tag": "OEIUserSetting.DualSense.TriggersEnabled", "kind": "bool", "default": True,
       "name": "DS_TriggersEnabled", "package": "/Game/Mods/OW2DualSense/DS_TriggersEnabled",
       "display_name": [1, 6564], "description": [1, 6565], "after": "EnableLightbar", "ship": True}
FLOAT_ROW = {"id": "haptics.shot_kick_gain", "tag": "OEIUserSetting.DualSense.ShotKickStrength", "kind": "float",
             "default": 0.6, "min": 0.0, "max": 1.0, "step": 0.05,
             "name": "DS_ShotKickStrength", "package": "/Game/Mods/OW2DualSense/DS_ShotKickStrength",
             "display_name": [1, 526], "description": [1, 526], "after": "EnableLightbar", "ship": False}
OFF_ROW = dict(ROW, id="haptics.shot_kick", tag="OEIUserSetting.DualSense.ShotKick", default=False,
               name="DS_ShotKick", package="/Game/Mods/OW2DualSense/DS_ShotKick", display_name=[1, 258],
               description=[1, 258], ship=False)


def float_template():
    """A float setting asset like the game's own ones."""
    path = "/Game/Settings/Sample/SampleScale"
    def f(name, v):
        return prop("Objects.FloatPropertyData", name, v)
    return {
        "NameMap": ["OEIUserSetting.Sample.Scale", "SampleScale", path, "/Script/CoreUObject", "Package",
                    "/Script/OEISettings", "Class", "OEIFloatSetting", "Default__OEIFloatSetting"],
        "FolderName": path,
        "Imports": [imp("OEIFloatSetting", -2, "/Script/CoreUObject", "Class"),
                    imp("/Script/OEISettings", 0, "/Script/CoreUObject", "Package")],
        "Exports": [export("SampleScale", [
            f("DefaultValue", 1.0), f("MinValue", 0.7), f("MaxValue", 1.3), f("StepSize", 0.01),
            locstring("DisplayName", 1, 200),
            locstring("Description", 1, 201),
            prop("Structs.StructPropertyData", "SettingTag",
                 [prop("Objects.NamePropertyData", "TagName", "OEIUserSetting.Sample.Scale")], StructType="GameplayTag"),
        ])],
    }


def controller_items(lst):
    cats = lst["Exports"][0]["Data"][0]["Value"]
    groups = mp.member(cats[1], "SubcategoryGroups")["Value"]
    return mp.member(groups[1], "SettingItemsInGroup")["Value"]


def setting_of(it):
    s = mp.member(it, "SettingToBuild")
    return {p["Name"]: p["Value"] for p in s["Value"]}


class Rows(unittest.TestCase):
    def test_shipped_rows_file_loads(self):
        rows = mp.load_rows(mp.DEFAULT_ROWS)
        self.assertEqual([r["id"] for r in rows["rows"]],
                         ["triggers.enabled", "haptics.shot_kick", "haptics.shot_kick_gain", "haptics.gain", "lightbar.enabled"])
        # Only the row the one-launch test covers ships until that test passes in the game.
        self.assertEqual([r["id"] for r in rows["rows"] if r["ship"]], ["triggers.enabled"])

    def test_shipped_rows_match_the_lua_reader(self):
        with open(LUA_ROWS, encoding="utf-8") as f:
            lua = f.read()
        lua_rows = {t: (i, k) for t, k, i in re.findall(r'tag = "([^"]+)", kind = "(\w+)", id = "([^"]+)"', lua)}
        for r in mp.load_rows(mp.DEFAULT_ROWS)["rows"]:
            self.assertEqual(lua_rows.get(r["tag"]), (r["id"], r["kind"]), r["id"])

    def test_good_rows_pass(self):
        for good in (ROW, OFF_ROW, FLOAT_ROW, dict(FLOAT_ROW, min=0, max=4, default=0.5, step=0.1)):
            mp.check_row(good)

    def test_bad_rows_are_refused(self):
        for bad in [dict(ROW, kind="int"), dict(ROW, default=1), dict(ROW, package="Game/x"),
                    dict(ROW, display_name=[1]), dict(ROW, tag="Other.Tag"), {k: v for k, v in ROW.items() if k != "after"},
                    {k: v for k, v in ROW.items() if k != "ship"},
                    dict(FLOAT_ROW, min=1, max=0), dict(FLOAT_ROW, default=2), dict(FLOAT_ROW, step=0),
                    dict(FLOAT_ROW, default=True), {k: v for k, v in FLOAT_ROW.items() if k != "step"}]:
            with self.assertRaises(mp.BuildError, msg=str(bad)):
                mp.check_row(bad)

    def test_selection_ships_only_ship_rows_unless_all(self):
        rows = [ROW, OFF_ROW, FLOAT_ROW]
        self.assertEqual([r["id"] for r in mp.selected(rows, False)], ["triggers.enabled"])
        self.assertEqual([r["id"] for r in mp.selected(rows, True)], [r["id"] for r in rows])


class SettingAsset(unittest.TestCase):
    def test_clone_carries_our_names_and_values(self):
        t = template()
        a = mp.setting_asset(t, ROW)
        self.assertEqual(a["FolderName"], ROW["package"])
        self.assertEqual(a["Exports"][0]["ObjectName"], "DS_TriggersEnabled")
        d = {p["Name"]: p for p in a["Exports"][0]["Data"]}
        self.assertIs(d["bDefaultValue"]["Value"], True)
        self.assertEqual([p["Value"] for p in d["DisplayName"]["Value"]], [1, 6564])
        self.assertEqual([p["Value"] for p in d["Description"]["Value"]], [1, 6565])
        self.assertEqual(d["SettingTag"]["Value"][0]["Value"], ROW["tag"])
        for n in (ROW["tag"], "DS_TriggersEnabled", ROW["package"]):
            self.assertIn(n, a["NameMap"])
        for n in ("OEIUserSetting.Sample.Toggle", "SampleToggle", "/Game/Settings/Sample/SampleToggle"):
            self.assertNotIn(n, a["NameMap"])
        self.assertEqual(t, template(), "the template is not changed")

    def test_template_with_other_properties_is_refused(self):
        t = template()
        t["Exports"][0]["Data"].append(prop("Objects.IntPropertyData", "PlatformRestriction", 2))
        with self.assertRaises(mp.BuildError):
            mp.setting_asset(t, ROW)

    def test_template_that_is_not_a_boolean_setting_is_refused(self):
        t = template()
        t["Imports"][0]["ObjectName"] = "OEIFloatSetting"
        with self.assertRaises(mp.BuildError):
            mp.setting_asset(t, ROW)


class OtherKinds(unittest.TestCase):
    def test_off_by_default_bool_leaves_out_the_default_as_the_game_does(self):
        a = mp.setting_asset(template(), OFF_ROW)
        names = [p["Name"] for p in a["Exports"][0]["Data"]]
        self.assertEqual(names, ["DisplayName", "Description", "SettingTag"])

    def test_float_carries_range_step_and_default(self):
        a = mp.setting_asset(float_template(), FLOAT_ROW)
        d = {p["Name"]: p["Value"] for p in a["Exports"][0]["Data"]}
        self.assertEqual((d["DefaultValue"], d["MinValue"], d["MaxValue"], d["StepSize"]), (0.6, 0.0, 1.0, 0.05))
        self.assertEqual(d["SettingTag"][0]["Value"], FLOAT_ROW["tag"])
        self.assertEqual(a["FolderName"], FLOAT_ROW["package"])

    def test_kind_and_template_must_agree(self):
        with self.assertRaises(mp.BuildError):
            mp.setting_asset(template(), FLOAT_ROW)
        with self.assertRaises(mp.BuildError):
            mp.setting_asset(float_template(), ROW)

    def test_float_import_names_the_float_class(self):
        c = mp.register(collection(), FLOAT_ROW)
        self.assertEqual(c["Imports"][4]["ClassName"], "OEIFloatSetting")
        self.assertIn("OEIFloatSetting", c["NameMap"])

    def test_several_rows_after_one_anchor_keep_file_order(self):
        lst = mp.add_rows(settings_list(), [ROW, OFF_ROW, FLOAT_ROW])
        items = controller_items(lst)
        self.assertEqual([it["Name"] for it in items], [str(i) for i in range(7)])
        refs = [setting_of(it)["SettingAssetToBuild"] for it in items]
        self.assertEqual(refs, [0, 0, 0, -5, -7, -9, 0])
        self.assertEqual([lst["Imports"][-r - 1]["ObjectName"] for r in refs[3:6]],
                         ["DS_TriggersEnabled", "DS_ShotKick", "DS_ShotKickStrength"])


class Stamp(unittest.TestCase):
    def test_records_build_rows_and_hashes(self):
        st = mp.stamp("26780545", [ROW], {"z.pak": b"a", "z.utoc": b"b"})
        self.assertEqual(st["game_build"], "26780545")
        self.assertEqual(st["steam_app"], 1449110)
        self.assertEqual(st["rows"], ["triggers.enabled"])
        self.assertEqual(st["files"]["z.pak"], "ca978112ca1bbdcafac231b39a23dc4da786eff8147c4e72b9807785afee48bb")

    def test_build_id_must_be_digits(self):
        for bad in ("", "abc", "12 3"):
            with self.assertRaises(mp.BuildError):
                mp.stamp(bad, [ROW], {})


class Register(unittest.TestCase):
    def test_appends_imports_and_one_entry(self):
        c = mp.register(collection(), ROW)
        imps = c["Imports"]
        self.assertEqual(len(imps), 6)
        self.assertEqual(imps[:4], collection()["Imports"], "existing imports keep their indices")
        self.assertEqual((imps[4]["ObjectName"], imps[4]["OuterIndex"], imps[4]["ClassName"]), ("DS_TriggersEnabled", -6, "OEIBooleanSetting"))
        self.assertEqual((imps[5]["ObjectName"], imps[5]["OuterIndex"], imps[5]["ClassName"]), (ROW["package"], 0, "Package"))
        arr = c["Exports"][0]["Data"][0]["Value"]
        self.assertEqual([(p["Name"], p["Value"]) for p in arr], [("0", -3), ("1", -5)])
        self.assertEqual(c["Exports"][0]["CreateBeforeSerializationDependencies"], [-3, -5])
        for n in ("DS_TriggersEnabled", ROW["package"]):
            self.assertIn(n, c["NameMap"])

    def test_twice_is_refused(self):
        with self.assertRaises(mp.BuildError):
            mp.register(mp.register(collection(), ROW), ROW)


class AddRow(unittest.TestCase):
    def test_inserted_after_the_anchor_and_renumbered(self):
        lst = mp.add_row(settings_list(), ROW)
        items = controller_items(lst)
        self.assertEqual([it["Name"] for it in items], ["0", "1", "2", "3", "4"])
        self.assertEqual([setting_of(it)["UserSettingToBuild"] for it in items],
                         ["ControllerRumble", "EnableAdaptiveTriggers", "EnableLightbar", "Invalid", "AutoSprint"])
        ours = setting_of(items[3])
        self.assertEqual(ours["SettingType"], "SubsystemAsset")
        self.assertEqual(ours["SettingAssetToBuild"], -5)
        self.assertEqual(lst["Imports"][4]["ObjectName"], "DS_TriggersEnabled")
        self.assertEqual(lst["Exports"][0]["CreateBeforeSerializationDependencies"], [-3, -5])

    def test_the_rest_of_the_list_is_unchanged(self):
        before = settings_list()
        after = mp.add_row(settings_list(), ROW)
        ours = controller_items(after).pop(3)
        for i, it in enumerate(controller_items(after)):
            it["Name"] = str(i)
        after["Imports"] = after["Imports"][:4]
        after["Exports"][0]["CreateBeforeSerializationDependencies"] = [-3]
        after["NameMap"] = [n for n in after["NameMap"] if n in before["NameMap"]]
        self.assertEqual(after, before)
        self.assertEqual(setting_of(ours)["SettingAssetToBuild"], -5)

    def test_missing_anchor_is_refused(self):
        with self.assertRaises(mp.BuildError):
            mp.add_row(settings_list(), dict(ROW, after="NoSuchSetting"))

    def test_no_subsystem_item_to_copy_is_refused(self):
        lst = settings_list()
        cats = lst["Exports"][0]["Data"][0]["Value"]
        groups = mp.member(cats[1], "SubcategoryGroups")["Value"]
        del groups[0]
        for i, g in enumerate(groups):
            g["Name"] = str(i)
        with self.assertRaises(mp.BuildError):
            mp.add_row(lst, ROW)


class Diff(unittest.TestCase):
    def test_same_asset_with_imports_reordered_has_no_difference(self):
        a = settings_list()
        b = copy.deepcopy(a)
        # Swap the two package imports' places as a zen round trip may; references follow.
        b["Imports"] = [b["Imports"][0], b["Imports"][1], b["Imports"][3], b["Imports"][2]]
        b["Imports"][3]["OuterIndex"] = -3
        b["Exports"][0]["CreateBeforeSerializationDependencies"] = [-4]
        cats = b["Exports"][0]["Data"][0]["Value"]
        g0 = mp.member(cats[1], "SubcategoryGroups")["Value"][0]
        mp.member(mp.member(g0, "SettingItemsInGroup")["Value"][0], "SettingToBuild")["Value"][2]["Value"] = -4
        b["Exports"][0]["SerialOffset"] = 1
        b["NameMap"] = list(reversed(b["NameMap"]))
        self.assertEqual(mp.diff(a, b), [])

    def test_added_row_is_the_only_difference(self):
        d = mp.diff(settings_list(), mp.add_row(settings_list(), ROW))
        self.assertTrue(d)
        self.assertTrue(all(any(k in line for k in ("SettingItemsInGroup", "Imports", "Dependencies")) for line in d), d)
        self.assertTrue(any(ROW["package"] in line for line in d), d)

    def test_changed_value_is_reported(self):
        a = template()
        b = copy.deepcopy(a)
        b["Exports"][0]["Data"][0]["Value"] = False
        self.assertEqual(len(mp.diff(a, b)), 1)


class TagsIni(unittest.TestCase):
    def test_lists_each_tag_once_sorted(self):
        rows = [ROW, dict(ROW, tag="OEIUserSetting.DualSense.A"), ROW]
        self.assertEqual(mp.tags_ini(rows),
                         "[/Script/GameplayTags.GameplayTagsList]\r\n"
                         'GameplayTagList=(Tag="OEIUserSetting.DualSense.A",DevComment="OW2DualSense")\r\n'
                         'GameplayTagList=(Tag="OEIUserSetting.DualSense.TriggersEnabled",DevComment="OW2DualSense")\r\n')


class Paths(unittest.TestCase):
    def test_package_to_file(self):
        self.assertEqual(mp.package_file("/Game/Mods/OW2DualSense/DS_X", "Arkansas"), "Arkansas/Content/Mods/OW2DualSense/DS_X.uasset")
        with self.assertRaises(mp.BuildError):
            mp.package_file("/Engine/X", "Arkansas")


# -- T42 probe pak: anchors on asset rows, a group of our own, our own strings ------------------------

PROBE_PREFIXES = ["OEIUserSetting.Controls.FifthSense.Probe", "OEIUserSetting.FifthSense.Probe"]
STRINGS = {"heading": {"id": 1970001, "text": "Fifth Sense"}, "e1": {"id": 1970003, "text": "Shot Kick"}}


def probe_row(**kw):
    r = dict(ROW, id="probe.a", tag="OEIUserSetting.Controls.FifthSense.ProbeA", name="FS_ProbeA",
             package="/Game/Mods/OW2DualSense/Probe/FS_ProbeA", ship=True)
    r.update(kw)
    return r


def groups_of(lst, category):
    for cat in mp.member(mp.only_export(lst, "l"), "CombinedSettingsList")["Value"]:
        if mp.member(cat, "SettingCategory")["Value"] == category:
            return mp.member(cat, "SubcategoryGroups")["Value"]
    raise AssertionError(category)


def asset_names(lst, items):
    out = []
    for it in items:
        i = setting_of(it)["SettingAssetToBuild"]
        out.append(lst["Imports"][-i - 1]["ObjectName"] if i < 0 else setting_of(it)["UserSettingToBuild"])
    return out


class ProbeRows(unittest.TestCase):
    def test_tag_prefixes_come_from_the_spec(self):
        mp.check_row(probe_row(), PROBE_PREFIXES)
        with self.assertRaises(mp.BuildError):
            mp.check_row(probe_row(tag="OEIUserSetting.DualSense.TriggersEnabled"), PROBE_PREFIXES)
        mp.check_row(ROW)

    def test_own_strings_resolve_to_the_gui_table(self):
        r = mp.check_row(probe_row(display_name={"own": "e1"}), PROBE_PREFIXES, STRINGS)
        self.assertEqual(mp.resolve_strings(r, STRINGS)["display_name"], [1, 1970003])
        with self.assertRaises(mp.BuildError):
            mp.check_row(probe_row(display_name={"own": "nope"}), PROBE_PREFIXES, STRINGS)

    def test_after_or_group_exactly_one(self):
        r = probe_row(group="fifthsense")
        del r["after"]
        mp.check_row(r, PROBE_PREFIXES)
        with self.assertRaises(mp.BuildError):
            mp.check_row(probe_row(group="fifthsense"), PROBE_PREFIXES)

    def test_anchor_on_an_asset_row(self):
        lst = mp.add_row(settings_list(), probe_row(after="A"))
        g = groups_of(lst, "Control")[0]
        self.assertEqual(asset_names(lst, mp.member(g, "SettingItemsInGroup")["Value"]), ["A", "FS_ProbeA"])

    def test_a_group_of_our_own_last_in_its_category(self):
        spec = {"id": "fifthsense", "category": "Control", "name": {"own": "heading"}, "description": [1, 45]}
        lst = mp.add_group(settings_list(), spec, STRINGS)
        gs = groups_of(lst, "Control")
        self.assertEqual(len(gs), 3)
        g = gs[2]
        self.assertEqual(g["Name"], "2")
        self.assertFalse(mp.member(g, "bUseSubcategoryEnum")["Value"])
        over = mp.member(g, "OverrideSubcategoryDefinition")
        self.assertEqual(mp.member(mp.member(over, "Name"), "StringID")["Value"], 1970001)
        self.assertEqual(mp.member(mp.member(over, "Description"), "StringID")["Value"], 45)
        self.assertEqual(mp.member(g, "SettingItemsInGroup")["Value"], [])
        rows = []
        for n in ("E1", "E2"):
            r = probe_row(id="probe." + n, tag="OEIUserSetting.Controls.FifthSense.Probe" + n, name="FS_Probe" + n,
                          package="/Game/Mods/OW2DualSense/Probe/FS_Probe" + n, group="fifthsense")
            del r["after"]
            rows.append(r)
        lst = mp.add_rows(lst, rows)
        g = groups_of(lst, "Control")[2]
        self.assertEqual(asset_names(lst, mp.member(g, "SettingItemsInGroup")["Value"]), ["FS_ProbeE1", "FS_ProbeE2"])
        with self.assertRaises(mp.BuildError):
            mp.add_group(lst, spec, STRINGS)


def bundle(tables):
    """A string table bundle set like the game's: {table name: {id: text}}."""
    def entry(i, text):
        return [prop("Objects.IntPropertyData", "Entries", i),
                prop("Structs.StructPropertyData", "Entries", [
                    prop("Objects.IntPropertyData", "ID", i), prop("Objects.StrPropertyData", "DefaultText", text),
                    prop("Objects.StrPropertyData", "FemaleText", None),
                    prop("Objects.StrPropertyData", "GenderNeutralText", None)], StructType="OEIStringEntry")]
    pairs = []
    for name, entries in tables.items():
        pairs.append([prop("Objects.NamePropertyData", "StringTables", name),
                      prop("Structs.StructPropertyData", "StringTables", [
                          prop("Objects.NamePropertyData", "Name", name),
                          prop("Objects.SetPropertyData", "StringsWithTokens", [3]),
                          prop("Objects.MapPropertyData", "Entries", [entry(i, t) for i, t in entries.items()])],
                          StructType="OEIStringTable")])
    path = "/Game/Exported/ARX1/Localized/enus/Text/Text_enus"
    return {"NameMap": [path, "Text_enus"] + list(tables) + ["StringTables", "Entries"], "FolderName": path,
            "Imports": [imp("StringTableBundleSet", -2, "/Script/CoreUObject", "Class"),
                        imp("/Script/OEIText", 0, "/Script/CoreUObject", "Package")],
            "Exports": [export("Text_enus", [prop("Objects.MapPropertyData", "StringTables", pairs),
                                             prop("Objects.IntPropertyData", "Hash", -428552535)])]}


SLOT = "/Game/Exported/BaseGame/Localized/enus/Text/Debug_ExcludeFromFinalBuilds"


class TextBundle(unittest.TestCase):
    def test_one_table_with_our_entries_under_the_slot_name(self):
        t = bundle({"game/gui": {6953: "[Stub] "}, "conversations/x": {5: "hello"}})
        b = mp.text_bundle(t, "game/gui", [(1970001, "Fifth Sense"), (1970003, "Shot Kick")], SLOT)
        self.assertEqual(b["FolderName"], SLOT)
        e = mp.only_export(b, "b")
        self.assertEqual(e["ObjectName"], "Debug_ExcludeFromFinalBuilds")
        self.assertEqual(mp.bundle_ids(b), {"game/gui": {1970001, 1970003}})
        self.assertNotIn("conversations/x", b["NameMap"])
        self.assertNotIn("Text_enus", b["NameMap"])
        self.assertIn(SLOT, b["NameMap"])
        self.assertNotIn("[Stub] ", json.dumps(b))
        self.assertNotEqual(mp.member(e, "Hash")["Value"], -428552535)
        table = mp.member(e, "StringTables")["Value"][0][1]
        self.assertEqual(mp.member(table, "StringsWithTokens")["Value"], [])
        self.assertIn("Fifth Sense", json.dumps(b))

    def test_the_count_of_names_used_by_exports_follows_the_dropped_names(self):
        t = bundle({"game/gui": {6953: "x"}, "conversations/x": {5: "y"}})
        t["NamesReferencedFromExportDataCount"] = len(t["NameMap"]) - 1
        b = mp.text_bundle(t, "game/gui", [(1970001, "Fifth Sense")], SLOT)
        self.assertEqual(b["NamesReferencedFromExportDataCount"], len(t["NameMap"]) - 2)
        self.assertLessEqual(b["NamesReferencedFromExportDataCount"], len(b["NameMap"]))

    def test_the_template_must_have_the_table(self):
        with self.assertRaises(mp.BuildError):
            mp.text_bundle(bundle({"game/items": {1: "x"}}), "game/gui", [(1970001, "x")], SLOT)

    def test_our_ids_must_be_unused_in_every_table(self):
        base = bundle({"game/gui": {45: "General"}, "game/items": {1970003: "x"}})
        mp.ids_unused([base], [1970001])
        with self.assertRaises(mp.BuildError):
            mp.ids_unused([base], [1970001, 1970003])

    def test_the_slot_must_be_empty_in_the_game(self):
        base = "../../../Arkansas/Content/Exported/BaseGame/Localized/enus/Text/Text_enus.uasset"
        ours = "Arkansas/Content/Exported/BaseGame/Localized/enus/Text/Debug_ExcludeFromFinalBuilds.uasset"
        listing = ["pakchunk0-Windows 1309 ExportBundleData 8429759 " + base]
        mp.slot_free(listing, ours, "Arkansas/Content/Exported/BaseGame/Localized/enus/Text/Text_enus.uasset")
        with self.assertRaises(mp.BuildError):
            mp.slot_free(listing + ["pakchunk1-Windows 99 ExportBundleData 10 ../../../" + ours], ours,
                         "Arkansas/Content/Exported/BaseGame/Localized/enus/Text/Text_enus.uasset")
        with self.assertRaises(mp.BuildError):
            mp.slot_free([], ours, "Arkansas/Content/Exported/BaseGame/Localized/enus/Text/Text_enus.uasset")


class ProbeFile(unittest.TestCase):
    """The launch-1 probe pak's rows file: safe to look at (T42 brief)."""
    def setUp(self):
        self.spec = mp.load_rows(os.path.join(HERE, "..", "menu-pak-probe.json"))

    def test_every_row_is_an_off_bool_with_a_probe_tag(self):
        rows = self.spec["rows"]
        self.assertEqual([r["id"] for r in rows], ["probe.a", "probe.c", "probe.b", "probe.d", "probe.e1", "probe.e2", "probe.e3"])
        for r in rows:
            self.assertEqual((r["kind"], r["default"]), ("bool", False), r["id"])
            self.assertIn("Probe", r["tag"], r["id"])
            self.assertFalse(r["tag"].startswith("OEIUserSetting.DualSense."), r["id"])
        self.assertEqual(len({r["tag"] for r in rows}), len(rows))

    def test_old_tags_are_refused(self):
        with self.assertRaises(mp.BuildError):
            mp.check_row(dict(self.spec["rows"][0], tag="OEIUserSetting.DualSense.TriggersEnabled"),
                         self.spec["tag_prefixes"], self.spec["strings"])

    def test_e3_has_an_own_label_and_description_and_the_group_an_own_title(self):
        e3 = [r for r in self.spec["rows"] if r["id"] == "probe.e3"][0]
        self.assertIsInstance(e3["display_name"], dict)
        self.assertIsInstance(e3["description"], dict)
        self.assertIsInstance(self.spec["groups"][0]["name"], dict)
        e2 = [r for r in self.spec["rows"] if r["id"] == "probe.e2"][0]
        self.assertIsInstance(e2["display_name"], list, "E2 shows the group even if our strings fail")

    def test_strings_go_to_the_empty_english_debug_slot(self):
        self.assertEqual(self.spec["text_bundle"]["package"],
                         "/Game/Exported/BaseGame/Localized/enus/Text/Debug_ExcludeFromFinalBuilds")


if __name__ == "__main__":
    unittest.main()
