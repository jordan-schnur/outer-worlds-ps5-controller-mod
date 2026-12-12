#!/usr/bin/env python3
"""Builds the mod's menu pak from a copy of the game: a fixed recipe, no judgement at run time.

    menu-pak.py build --extracted DIR --usmap game.usmap --assetjson PATH --pakfile PATH --retoc PATH \\
        --work DIR -o OUTDIR --game-build ID [--rows FILE] [--all-rows]
    menu-pak.py diff ORIGINAL.json REBUILT.json

`build` reads the game's assets from DIR, a legacy (.uasset/.uexp) extraction in the game's own folder
layout (`retoc to-legacy` writes one): the menu list, the settings collection, and one of the game's own
settings per row kind (bool, float) used as the template for ours. For every row marked to ship (every
row with --all-rows) it
  - writes a new setting asset, a copy of the template with our name, tag, strings, default and range;
  - registers it in the settings collection, so the settings subsystem creates and saves its value;
  - adds a SubsystemAsset item for it to the menu list after the row's `after` setting (rows behind the
    same setting keep the rows file's order).
It then writes a Gameplay Tags ini naming each row's tag (the tag must be registered before the asset's
SettingTag loads), puts the ini in a legacy .pak, and packs the assets into an IoStore container beside
it: OUTDIR/<pak_name>.utoc, .ucas and .pak, plus <pak_name>.json recording the Steam build id the
extraction came from, the rows, and the files' SHA-256.

`diff` compares two UAssetAPI JSON files by meaning rather than bytes: references are compared by the
path they point to, so a round trip that renumbers imports shows no difference. It prints one line per
difference and exits 1 when there is any.

The helpers it runs are built from this repo: tools/game-menu/assetjson (UAssetAPI, .uasset <-> JSON) and
tools/game-menu/pakfile (repak, the ini pak), plus retoc for the container. The output holds edited
copies of two of the game's assets: it is a release artefact, never committed, rebuilt after every game
patch, and the only thing from the game that ships (AGENTS.md, "Game files"). Python 3, standard library
only.
"""
import argparse
import copy
import difflib
import hashlib
import json
import os
import shutil
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
DEFAULT_ROWS = os.path.join(HERE, "menu-pak-rows.json")
STEAM_APP = 1449110
CLASSES = {"bool": "OEIBooleanSetting", "float": "OEIFloatSetting"}


class BuildError(Exception):
    """Raised when an input is not shaped as the recipe expects; the message names what."""


# -- reading UAssetAPI's JSON --------------------------------------------------------------------------

def member(struct, name):
    """The property called `name` inside a struct or export's list of properties."""
    values = struct["Value"] if isinstance(struct, dict) and "Value" in struct else struct["Data"]
    found = [p for p in values if p.get("Name") == name]
    if len(found) != 1:
        raise BuildError("expected one property %r, found %d" % (name, len(found)))
    return found[0]


def kind(p):
    return p["$type"].split(",")[0].rsplit(".", 1)[-1]


def only_export(asset, what):
    if len(asset.get("Exports", [])) != 1:
        raise BuildError("%s: expected one export" % what)
    return asset["Exports"][0]


def ensure_name(asset, name):
    if name not in asset["NameMap"]:
        asset["NameMap"].append(name)


def add_imports(asset, row, what):
    """Appends the row's asset import and its package import; returns the asset import's index.

    Appending keeps every existing negative index valid, so nothing else in the asset needs rewriting."""
    if any(i["ObjectName"] == row["package"] for i in asset["Imports"]):
        raise BuildError("%s already imports %s" % (what, row["package"]))
    n = len(asset["Imports"])
    asset["Imports"].append({"$type": "UAssetAPI.Import, UAssetAPI", "ObjectName": row["name"], "OuterIndex": -(n + 2),
                             "ClassPackage": "/Script/OEISettings", "ClassName": CLASSES[row["kind"]],
                             "PackageName": None, "bImportOptional": False})
    asset["Imports"].append({"$type": "UAssetAPI.Import, UAssetAPI", "ObjectName": row["package"], "OuterIndex": 0,
                             "ClassPackage": "/Script/CoreUObject", "ClassName": "Package",
                             "PackageName": None, "bImportOptional": False})
    for name in (row["name"], row["package"], "/Script/OEISettings", CLASSES[row["kind"]], "/Script/CoreUObject", "Package"):
        ensure_name(asset, name)
    # The loader must create the setting object before it can fill a reference to it.
    only_export(asset, what)["CreateBeforeSerializationDependencies"].append(-(n + 1))
    return -(n + 1)


# -- rows --------------------------------------------------------------------------------------------

def is_number(v):
    return isinstance(v, (int, float)) and not isinstance(v, bool)


def check_row(row):
    need = ("id", "tag", "kind", "default", "name", "package", "display_name", "description", "after", "ship")
    missing = [k for k in need if k not in row]
    if missing:
        raise BuildError("row %s: missing %s" % (row.get("id"), ", ".join(missing)))
    if row["kind"] not in CLASSES:
        raise BuildError("row %s: kind must be bool or float" % row["id"])
    if not isinstance(row["ship"], bool):
        raise BuildError("row %s: ship must be true or false" % row["id"])
    if row["kind"] == "bool" and not isinstance(row["default"], bool):
        raise BuildError("row %s: a bool row's default must be true or false" % row["id"])
    if row["kind"] == "float":
        for k in ("min", "max", "step"):
            if not is_number(row.get(k)):
                raise BuildError("row %s: a float row needs a number %s" % (row["id"], k))
        if not is_number(row["default"]):
            raise BuildError("row %s: a float row's default must be a number" % row["id"])
        if not (row["min"] < row["max"] and row["step"] > 0 and row["min"] <= row["default"] <= row["max"]):
            raise BuildError("row %s: needs min < max, step > 0 and min <= default <= max" % row["id"])
    if not row["tag"].startswith("OEIUserSetting.DualSense."):
        raise BuildError("row %s: tag must be under OEIUserSetting.DualSense." % row["id"])
    if not row["package"].startswith("/Game/") or not row["package"].endswith("/" + row["name"]):
        raise BuildError("row %s: package must be /Game/.../%s" % (row["id"], row["name"]))
    for k in ("display_name", "description"):
        v = row[k]
        if not (isinstance(v, list) and len(v) == 2 and all(isinstance(x, int) for x in v)):
            raise BuildError("row %s: %s must be [string table id, string id]" % (row["id"], k))
    return row


def selected(rows, all_rows):
    """The rows to build: those marked to ship, or every row for a test build."""
    return [r for r in rows if all_rows or r["ship"]]


def load_rows(path):
    with open(path, encoding="utf-8") as f:
        rows = json.load(f)
    for r in rows["rows"]:
        check_row(r)
    return rows


# -- the three edits ---------------------------------------------------------------------------------

TEMPLATE_PROPS = {
    "bool": ["bDefaultValue", "DisplayName", "Description", "SettingTag"],
    "float": ["DefaultValue", "MinValue", "MaxValue", "StepSize", "DisplayName", "Description", "SettingTag"],
}


def setting_asset(template, row):
    """A new setting asset: the template of the row's kind with our name, package, tag, strings and values."""
    a = copy.deepcopy(template)
    exp = only_export(a, "template")
    cls = a["Imports"][-exp["ClassIndex"] - 1] if exp["ClassIndex"] < 0 else None
    if not cls or cls["ObjectName"] != CLASSES[row["kind"]]:
        raise BuildError("template is not an %s" % CLASSES[row["kind"]])
    want = TEMPLATE_PROPS[row["kind"]]
    if [p["Name"] for p in exp["Data"]] != want:
        raise BuildError("template properties are %s, expected %s" % ([p["Name"] for p in exp["Data"]], want))
    old_tag = member(member(exp, "SettingTag"), "TagName")["Value"]
    renames = {old_tag: row["tag"], exp["ObjectName"]: row["name"], a["FolderName"]: row["package"]}
    a["NameMap"] = [renames.get(n, n) for n in a["NameMap"]]
    for n in renames.values():
        ensure_name(a, n)
    a["FolderName"] = row["package"]
    exp["ObjectName"] = row["name"]
    if row["kind"] == "bool":
        if row["default"]:
            member(exp, "bDefaultValue")["Value"] = True
        else:
            # Unversioned properties leave out a value equal to the class default, so the game's own
            # off-by-default settings (UseAlternateShoulder, UseXboxSaves) have no bDefaultValue at all.
            exp["Data"] = [p for p in exp["Data"] if p["Name"] != "bDefaultValue"]
    else:
        for prop_name, key in (("DefaultValue", "default"), ("MinValue", "min"), ("MaxValue", "max"), ("StepSize", "step")):
            member(exp, prop_name)["Value"] = float(row[key])
    for prop_name, key in (("DisplayName", "display_name"), ("Description", "description")):
        loc = member(exp, prop_name)
        member(loc, "StringTableID")["Value"], member(loc, "StringID")["Value"] = row[key]
    member(member(exp, "SettingTag"), "TagName")["Value"] = row["tag"]
    return a


def register(collection, row):
    """The settings collection with the row's asset appended to SettingAssets."""
    c = copy.deepcopy(collection)
    index = add_imports(c, row, "settings collection")
    arr = member(only_export(c, "settings collection"), "SettingAssets")
    if arr.get("ArrayType") != "ObjectProperty" or not arr["Value"]:
        raise BuildError("SettingAssets is not a non-empty object array")
    entry = copy.deepcopy(arr["Value"][-1])
    entry["Name"], entry["Value"] = str(len(arr["Value"])), index
    arr["Value"].append(entry)
    return c


def all_items(lst):
    """(items array, position) for every menu item in the list, in order."""
    out = []
    for cat in member(only_export(lst, "menu list"), "CombinedSettingsList")["Value"]:
        for g in member(cat, "SubcategoryGroups")["Value"]:
            items = member(g, "SettingItemsInGroup")["Value"]
            out.extend((items, i) for i in range(len(items)))
    return out


def setting_fields(it):
    return {p["Name"]: p for p in member(it, "SettingToBuild")["Value"]}


def add_row(lst, row, skip=0):
    """The menu list with a SubsystemAsset item for the row right after its `after` setting.

    The new item is a copy of one of the list's own SubsystemAsset items, so every flag the game's
    writer set on it is kept; only the asset reference changes. `skip` places it that many items further
    down, after rows already added behind the same anchor."""
    out = copy.deepcopy(lst)
    items = all_items(out)
    anchors = [(arr, i) for arr, i in items if setting_fields(arr[i])["UserSettingToBuild"]["Value"] == row["after"]]
    if len(anchors) != 1:
        raise BuildError("menu list: expected one %s item, found %d" % (row["after"], len(anchors)))
    samples = [arr[i] for arr, i in items
               if setting_fields(arr[i])["SettingType"]["Value"] == "SubsystemAsset"
               and setting_fields(arr[i])["UserSettingToBuild"]["Value"] == "Invalid"]
    if not samples:
        raise BuildError("menu list: no SubsystemAsset item to copy")
    index = add_imports(out, row, "menu list")
    new = copy.deepcopy(samples[0])
    setting_fields(new)["SettingAssetToBuild"]["Value"] = index
    arr, at = anchors[0]
    arr.insert(at + 1 + skip, new)
    for i, it in enumerate(arr):
        it["Name"] = str(i)
    return out


def add_rows(lst, rows):
    """The menu list with every row added; rows behind the same anchor keep their order in the rows file."""
    placed = {}
    for row in rows:
        lst = add_row(lst, row, placed.get(row["after"], 0))
        placed[row["after"]] = placed.get(row["after"], 0) + 1
    return lst


def stamp(game_build, rows, files):
    """What the release records beside the pak: the game build it was made from, its rows, and file hashes."""
    if not (isinstance(game_build, str) and game_build.isdigit()):
        raise BuildError("game build must be Steam's numeric build id, got %r" % game_build)
    return {"game_build": game_build, "steam_app": STEAM_APP, "rows": [r["id"] for r in rows],
            "files": {name: hashlib.sha256(data).hexdigest() for name, data in sorted(files.items())}}


def tags_ini(rows):
    lines = ["[/Script/GameplayTags.GameplayTagsList]"]
    for tag in sorted({r["tag"] for r in rows}):
        lines.append('GameplayTagList=(Tag="%s",DevComment="OW2DualSense")' % tag)
    return "".join(l + "\r\n" for l in lines)


def package_file(package, project):
    if not package.startswith("/Game/"):
        raise BuildError("not a /Game/ package: %s" % package)
    return "%s/Content/%s.uasset" % (project, package[len("/Game/"):])


# -- comparing by meaning ----------------------------------------------------------------------------

IGNORED = {"ArrayIndex", "SerialOffset", "SerialSize"}


def import_path(asset, i):
    """A stable description of import -i-1 (or export i-1): outer chain plus class."""
    if i == 0:
        return "null"
    if i > 0:
        return "export:" + asset["Exports"][i - 1]["ObjectName"]
    im = asset["Imports"][-i - 1]
    outer = import_path(asset, im["OuterIndex"]) if im["OuterIndex"] else ""
    return "%s%s(%s.%s)" % (outer + "/" if outer else "", im["ObjectName"], im["ClassPackage"], im["ClassName"])


def resolved(asset, node):
    """The property tree with object references replaced by what they point to and noise left out."""
    if isinstance(node, list):
        return [resolved(asset, x) for x in node]
    if not isinstance(node, dict):
        return node
    out = {}
    for k, v in node.items():
        if k in IGNORED:
            continue
        if k == "Value" and node.get("$type", "").startswith("UAssetAPI.PropertyTypes.Objects.ObjectPropertyData"):
            out[k] = import_path(asset, v)
        else:
            out[k] = resolved(asset, v)
    return out


def element_key(x):
    """An array element compared without its index name, so an insertion shows as one added element."""
    if isinstance(x, dict):
        x = {k: v for k, v in x.items() if k != "Name"}
    return json.dumps(x, sort_keys=True)


def flat_diff(a, b, path, out):
    """Appends one line per difference; paths read as property names, array elements as [index]."""
    if isinstance(a, list) and isinstance(b, list):
        ka, kb = [element_key(x) for x in a], [element_key(x) for x in b]
        for op, a0, a1, b0, b1 in difflib.SequenceMatcher(None, ka, kb, autojunk=False).get_opcodes():
            if op == "equal":
                continue
            if op == "replace" and a1 - a0 == b1 - b0:
                for k in range(a1 - a0):
                    flat_diff(a[a0 + k], b[b0 + k], "%s[%d]" % (path, a0 + k), out)
                continue
            out += ["- %s[%d] %s" % (path, k, ka[k]) for k in range(a0, a1)]
            out += ["+ %s[%d] %s" % (path, k, kb[k]) for k in range(b0, b1)]
        return
    if isinstance(a, dict) and isinstance(b, dict):
        for k in sorted(set(a) | set(b)):
            if k == "Name":
                continue
            name = a.get("Name") if isinstance(a.get("Name"), str) and not a.get("Name", "").isdigit() else None
            sub = "%s.%s" % (path, name) if k == "Value" and name else ("%s" % path if k == "Value" else "%s.%s" % (path, k))
            if k not in a:
                out.append("+ %s %s" % (sub, json.dumps(b[k], sort_keys=True)))
            elif k not in b:
                out.append("- %s %s" % (sub, json.dumps(a[k], sort_keys=True)))
            else:
                flat_diff(a[k], b[k], sub, out)
        return
    if a != b:
        out.append("~ %s %s -> %s" % (path, json.dumps(a), json.dumps(b)))


def diff(a, b):
    """Differences between two assets by meaning: imports and dependencies as sets, export data as trees."""
    out = []
    ia = {import_path(a, -i - 1) for i in range(len(a["Imports"]))}
    ib = {import_path(b, -i - 1) for i in range(len(b["Imports"]))}
    out += ["- Imports %s" % x for x in sorted(ia - ib)] + ["+ Imports %s" % x for x in sorted(ib - ia)]
    ea = {e["ObjectName"]: e for e in a["Exports"]}
    eb = {e["ObjectName"]: e for e in b["Exports"]}
    out += ["- Exports %s" % x for x in sorted(set(ea) - set(eb))] + ["+ Exports %s" % x for x in sorted(set(eb) - set(ea))]
    for name in sorted(set(ea) & set(eb)):
        for dep in ("CreateBeforeSerializationDependencies", "SerializationBeforeCreateDependencies",
                    "SerializationBeforeSerializationDependencies", "CreateBeforeCreateDependencies"):
            da = {import_path(a, i) for i in ea[name].get(dep, [])}
            db = {import_path(b, i) for i in eb[name].get(dep, [])}
            out += ["- %s.%s %s" % (name, dep, x) for x in sorted(da - db)]
            out += ["+ %s.%s %s" % (name, dep, x) for x in sorted(db - da)]
        flat_diff(resolved(a, ea[name]["Data"]), resolved(b, eb[name]["Data"]), name, out)
        for k in ("ObjectFlags", "bIsAsset"):
            if ea[name].get(k) != eb[name].get(k):
                out.append("~ %s.%s %s -> %s" % (name, k, ea[name].get(k), eb[name].get(k)))
    return out


# -- the build ---------------------------------------------------------------------------------------

def tool_cmd(path):
    return ["dotnet", path] if path.endswith(".dll") else [path]


def run(cmd):
    print("+ " + " ".join(cmd), flush=True)
    subprocess.run(cmd, check=True)


def read_json(path):
    with open(path, encoding="utf-8") as f:
        return json.load(f)


def write_json(path, data):
    os.makedirs(os.path.dirname(path), exist_ok=True)
    with open(path, "w", encoding="utf-8") as f:
        json.dump(data, f, indent=1, sort_keys=False)
        f.write("\n")


def build(args):
    spec = load_rows(args.rows)
    rows = selected(spec["rows"], args.all_rows)
    if not rows:
        raise BuildError("no rows to build")
    assets, project = spec["assets"], spec["project"]
    stamp(args.game_build, rows, {})
    if os.path.exists(args.work) and os.listdir(args.work):
        raise BuildError("work directory %s is not empty" % args.work)
    src_json = os.path.join(args.work, "json-in")
    out_json = os.path.join(args.work, "json-out")
    stage = os.path.join(args.work, "stage")
    os.makedirs(src_json)
    aj = tool_cmd(args.assetjson)

    sources = {"list": assets["list"], "collection": assets["collection"]}
    for k in sorted({r["kind"] for r in rows}):
        sources["template-" + k] = assets["templates"][k]
    loaded = {}
    for key, rel in sorted(sources.items()):
        src = os.path.join(args.extracted, rel)
        if not os.path.isfile(src):
            raise BuildError("missing %s in the extraction: %s" % (key, src))
        dst = os.path.join(src_json, key + ".json")
        run(aj + ["to-json", src, args.usmap, dst])
        loaded[key] = read_json(dst)

    lst, coll = loaded["list"], loaded["collection"]
    made = {}
    for row in rows:
        made[package_file(row["package"], project)] = setting_asset(loaded["template-" + row["kind"]], row)
        coll = register(coll, row)
    lst = add_rows(lst, rows)
    made[assets["list"]] = lst
    made[assets["collection"]] = coll

    for rel, data in sorted(made.items()):
        j = os.path.join(out_json, rel[:-len(".uasset")] + ".json")
        write_json(j, data)
        dst = os.path.join(stage, rel)
        os.makedirs(os.path.dirname(dst), exist_ok=True)
        run(aj + ["to-asset", j, args.usmap, dst])

    ini = os.path.join(args.work, "tags.ini")
    with open(ini, "w", encoding="utf-8", newline="") as f:
        f.write(tags_ini(rows))
    os.makedirs(args.out, exist_ok=True)
    base = os.path.join(args.out, spec["pak_name"])
    for ext in (".pak", ".utoc", ".ucas", ".json"):
        if os.path.exists(base + ext):
            raise BuildError("%s exists; remove it or choose another output directory" % (base + ext))
    # retoc keeps a .pak already beside the .utoc and only creates an empty one when there is none,
    # so the ini pak goes first.
    run([args.pakfile, "write", base + ".pak", "%s=%s" % (spec["tags_ini"], ini)])
    run([args.retoc, "to-zen", "--version", spec["engine"], stage, base + ".utoc"])
    files = {}
    for ext in (".pak", ".utoc", ".ucas"):
        with open(base + ext, "rb") as f:
            files[spec["pak_name"] + ext] = f.read()
        print("%s%s %d bytes" % (base, ext, len(files[spec["pak_name"] + ext])))
    # The installer compares game_build with the installed game's Steam build id and warns on a mismatch.
    write_json(base + ".json", stamp(args.game_build, rows, files))
    print("%s.json rows %s, game build %s" % (base, ", ".join(r["id"] for r in rows), args.game_build))


def main(argv):
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    sub = ap.add_subparsers(dest="cmd", required=True)
    b = sub.add_parser("build")
    b.add_argument("--extracted", required=True)
    b.add_argument("--usmap", required=True)
    b.add_argument("--assetjson", required=True)
    b.add_argument("--pakfile", required=True)
    b.add_argument("--retoc", required=True)
    b.add_argument("--work", required=True)
    b.add_argument("-o", "--out", required=True)
    b.add_argument("--rows", default=DEFAULT_ROWS)
    b.add_argument("--game-build", required=True,
                   help="Steam build id of the install the extraction came from (buildid in appmanifest_1449110.acf)")
    b.add_argument("--all-rows", action="store_true", help="build every row, not only those marked to ship (test paks)")
    d = sub.add_parser("diff")
    d.add_argument("a")
    d.add_argument("b")
    args = ap.parse_args(argv)
    try:
        if args.cmd == "build":
            build(args)
            return 0
        lines = diff(read_json(args.a), read_json(args.b))
        for line in lines:
            print(line)
        return 1 if lines else 0
    except BuildError as e:
        print("menu-pak: %s" % e, file=sys.stderr)
        return 2


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
