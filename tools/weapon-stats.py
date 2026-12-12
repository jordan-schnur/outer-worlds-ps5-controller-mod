#!/usr/bin/env python3
"""Builds a per-weapon stats table from an Unreal game's own assets, with no judgement involved.

Pipeline: tools/extract-data writes one JSON per asset (patterns come from the field map), this script
reads those JSON files, follows each weapon's class chain and object references, and applies the field
map (tools/weapon-stats-fields.json) to produce weapon_stats.json. Rerun it after a game patch; to adapt
it to another game change only the field map. Standard library only.

  weapon-stats.py extract --extractor CMD --game DIR --usmap FILE --assets DIR
  weapon-stats.py build   --assets DIR --out weapon_stats.json
  weapon-stats.py summary --stats weapon_stats.json
  weapon-stats.py run     --extractor CMD --game DIR --usmap FILE --assets DIR --out weapon_stats.json

The output is derived from game data: keep it local, never commit it.
"""
import argparse
import glob
import json
import os
import re
import shlex
import statistics
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
DEFAULT_MAP = os.path.join(HERE, "weapon-stats-fields.json")
MISSING = object()


def load_map(path=None):
    with open(path or DEFAULT_MAP, encoding="utf-8") as f:
        return json.load(f)


# ---- asset index -------------------------------------------------------------------------------

class Index:
    """Every export of every extracted asset, findable by package and name."""

    def __init__(self, assets_dir):
        self.by_pkg_name = {}
        self.cdo = {}
        self.cls = {}
        self.exports = []
        for path in sorted(glob.glob(os.path.join(assets_dir, "*.json"))):
            try:
                with open(path, encoding="utf-8") as f:
                    data = json.load(f)
            except (OSError, ValueError):
                continue
            if not isinstance(data, list):
                continue
            for e in data:
                if not isinstance(e, dict) or "Name" not in e:
                    continue
                # Subobjects carry no Package of their own; their Outer names the asset they live in.
                if not e.get("Package") and isinstance(e.get("Outer"), dict):
                    outer = e["Outer"].get("ObjectPath")
                    if isinstance(outer, str) and "." in outer:
                        e["Package"] = outer.rsplit(".", 1)[0]
                self.exports.append(e)
                self.by_pkg_name.setdefault((e.get("Package"), e["Name"]), []).append(e)
                if e["Name"].startswith("Default__"):
                    self.cdo.setdefault(e["Name"], e)
                if e.get("Type") == "BlueprintGeneratedClass":
                    self.cls.setdefault(e["Name"], e)

    def find(self, package, name, type_=None):
        for e in self.by_pkg_name.get((package, name), []):
            if type_ is None or e.get("Type") == type_:
                return e
        return None


def _quoted(text):
    m = re.match(r"^(\w+)'(.*)'$", text or "")
    return (m.group(1), m.group(2)) if m else (None, None)


def resolve_ref(index, ref):
    """An object reference ({ObjectName, ObjectPath}) or a soft asset path ({AssetPathName}) to an export."""
    if not isinstance(ref, dict):
        return None
    if "AssetPathName" in ref:
        path = ref["AssetPathName"]
        if not isinstance(path, str) or "." not in path:
            return None
        package, name = path.rsplit(".", 1)
        return index.find(package, name) or (index.find(package, "Default__" + name) if name.endswith("_C") else None)
    type_, inner = _quoted(ref.get("ObjectName"))
    obj_path = ref.get("ObjectPath")
    if not inner or not isinstance(obj_path, str) or "." not in obj_path:
        return None
    package = obj_path.rsplit(".", 1)[0]
    name = inner.split(":")[-1]
    return index.find(package, name, type_) or index.find(package, name)


def template_chain(index, export):
    """The export, then its template parents (archetypes), nearest first."""
    out, seen = [], set()
    while export is not None and id(export) not in seen:
        seen.add(id(export))
        out.append(export)
        export = resolve_ref(index, export.get("Template"))
    return out


def class_chain(index, weapon_cdo):
    """The weapon's class defaults, then its parent classes' defaults."""
    out, seen = [], set()
    cdo = weapon_cdo
    while cdo is not None and cdo["Name"] not in seen:
        seen.add(cdo["Name"])
        out.append(cdo)
        bgc = index.cls.get(cdo.get("Type"))
        _, parent = _quoted(((bgc or {}).get("Super") or {}).get("ObjectName"))
        cdo = index.cdo.get("Default__" + parent) if parent else None
    return out


# ---- value access ------------------------------------------------------------------------------

def walk(props, path):
    """The member at `path` (dots, [n] indexes, a trailing # for length), or MISSING."""
    want_len = path.endswith("#")
    if want_len:
        path = path[:-1]
    cur = props
    for tok in path.split("."):
        m = re.match(r"^([^\[]+)((?:\[\d+\])*)$", tok)
        if not m or not isinstance(cur, dict) or m.group(1) not in cur:
            return MISSING
        cur = cur[m.group(1)]
        for idx in re.findall(r"\[(\d+)\]", m.group(2)):
            if not isinstance(cur, list) or int(idx) >= len(cur):
                return MISSING
            cur = cur[int(idx)]
    if want_len:
        return len(cur) if isinstance(cur, list) else MISSING
    return cur


class Layers:
    """An object seen through the places its values can come from, strongest first."""

    def __init__(self, exports):
        self.exports = []
        seen = set()
        for e in exports:
            if e is not None and id(e) not in seen:
                seen.add(id(e))
                self.exports.append(e)

    def get(self, path):
        for e in self.exports:
            v = walk(e.get("Properties") or {}, path)
            if v is not MISSING:
                return v, {"asset": e.get("Package"), "object": e.get("Name"), "member": path}
        return MISSING, None

    def meta(self, what):
        if not self.exports:
            return MISSING, None
        e = self.exports[0]
        v = e.get("Type") if what == "type" else e.get("Package")
        return v, {"asset": e.get("Package"), "object": e.get("Name"), "member": "@" + what}


def with_class_defaults(index, exports):
    """Subobject layers, then the class defaults of the subobject's own class and their templates."""
    layers = []
    for e in exports:
        layers += template_chain(index, e)
    if exports:
        cdo = index.cdo.get("Default__" + str(exports[0].get("Type")))
        layers += template_chain(index, cdo)
    return Layers(layers)


def source_layers(index, fmap, name, weapon_chain, cache):
    if name in cache:
        return cache[name]
    spec = fmap["sources"][name]
    kind = spec["kind"]
    if kind == "weapon":
        layers = Layers(weapon_chain)
    elif kind == "ref":
        if spec["from"] == "weapon":
            subs = []
            for w in weapon_chain:
                subs.append(resolve_ref(index, (w.get("Properties") or {}).get(spec["path"])))
            layers = with_class_defaults(index, [s for s in subs if s is not None])
        else:
            parent = source_layers(index, fmap, spec["from"], weapon_chain, cache)
            v, _ = parent.get(spec["path"])
            target = resolve_ref(index, v) if v is not MISSING else None
            layers = with_class_defaults(index, [target] if target else [])
    elif kind == "follow":
        parent = source_layers(index, fmap, spec["from"], weapon_chain, cache)
        v, _ = parent.get(spec["path"])
        target = resolve_ref(index, v) if v is not MISSING else None
        layers = Layers(template_chain(index, target) if target else [])
    else:
        raise ValueError("unknown source kind %r" % kind)
    cache[name] = layers
    return layers


def transform(value, how):
    if how is None:
        return value
    if how == "enum":
        return value.split("::")[-1] if isinstance(value, str) else value
    if how == "refname":
        if isinstance(value, dict):
            _, inner = _quoted(value.get("ObjectName"))
            return inner.split(":")[-1] if inner else None
        return value
    if how == "assetname":
        if isinstance(value, str):
            return value.rsplit("/", 1)[-1].split(".")[0]
        return value
    if how == "tag":
        return value.get("TagName") if isinstance(value, dict) else value
    raise ValueError("unknown transform %r" % how)


def derive(op, a, b):
    if a is None or b is None or isinstance(a, bool) or isinstance(b, bool):
        return None
    if not isinstance(a, (int, float)) or not isinstance(b, (int, float)):
        return None
    if op == "mul":
        return a * b
    if op == "div":
        return a / b if b else None
    raise ValueError("unknown derive op %r" % op)


# ---- build ------------------------------------------------------------------------------------

def read_stat(index, fmap, spec, weapon_chain, cache):
    layers = source_layers(index, fmap, spec["source"], weapon_chain, cache)
    if "meta" in spec:
        v, src = layers.meta(spec["meta"])
    elif "label_if_present" in spec:
        v, src = spec.get("else"), None
        for label, path in spec["label_if_present"]:
            got, s = layers.get(path)
            if got is not MISSING and got not in ("", None, "None"):
                v, src = label, s
                break
    else:
        v, src = layers.get(spec["path"])
        if v is not MISSING:
            v = transform(v, spec.get("transform"))
    return (None if v is MISSING else v), src


def build(assets_dir, fmap):
    index = Index(assets_dir)
    wspec = fmap["weapon"]
    type_re = re.compile(wspec["type_regex"])
    family_re = re.compile(wspec["family_regex"])
    tier_re = re.compile(wspec["tier_regex"])
    flag_res = {k: re.compile(v) for k, v in wspec.get("flags", {}).items()}
    name_path = fmap["name"]["path"]
    table_default = fmap["name"].get("default_table")

    weapons = []
    for e in index.exports:
        if e["Name"].startswith("Default__") and type_re.match(str(e.get("Type"))):
            weapons.append(e)
    weapons.sort(key=lambda e: (e.get("Package") or "", e["Name"]))

    out = []
    for cdo in weapons:
        chain = class_chain(index, cdo)
        cache = {}
        pkg = cdo.get("Package") or ""
        fam = family_re.search(pkg + "/")
        tier = tier_re.search(pkg)
        weapon_layers = Layers(chain)
        sid, _ = weapon_layers.get(name_path + ".StringID")
        tid, _ = weapon_layers.get(name_path + ".StringTableID")
        entry = {
            "class": cdo["Type"],
            "package": pkg,
            "family": fam.group(1) if fam else None,
            "tier": tier.group(1) if tier else None,
            "flags": {k: bool(r.search(pkg) or r.search(cdo["Type"])) for k, r in flag_res.items()},
            "name": {"string_table_id": table_default if tid is MISSING else tid,
                     "string_id": None if sid is MISSING else sid},
            "stats": {},
        }
        values = {}
        for stat, spec in fmap["stats"].items():
            if "derive" in spec:
                a = values.get(spec["a"]) if isinstance(spec["a"], str) else spec["a"]
                b = values.get(spec["b"]) if isinstance(spec["b"], str) else spec["b"]
                v, src = derive(spec["derive"], a, b), {"derive": spec["derive"], "a": spec["a"], "b": spec["b"]}
            else:
                v, src = read_stat(index, fmap, spec, chain, cache)
            values[stat] = v
            entry["stats"][stat] = {"value": v, "source": src}
        apply_assumed(entry, fmap.get("assumed_defaults", {}))
        out.append(entry)
    return out


def apply_assumed(entry, rules):
    """Fills a null stat from the field map's assumed_defaults when its `when` conditions hold.

    These are the only inferences in the pipeline: a value the assets omit because it equals a native
    default that no asset states. Each filled stat says so in its source, so a reader can discard them."""
    for stat, rule in rules.items():
        cur = entry["stats"].get(stat)
        if cur is None or cur["value"] is not None:
            continue
        ok = all(isinstance(entry["stats"].get(k, {}).get("value"), str) and re.search(rx, entry["stats"][k]["value"])
                 for k, rx in rule.get("when", {}).items())
        if ok:
            cur["value"] = rule["value"]
            cur["source"] = {"assumed_default": True, "why": rule.get("why")}


# ---- summary ----------------------------------------------------------------------------------

def numeric(v):
    return isinstance(v, (int, float)) and not isinstance(v, bool)


def summarise(table, fmap, exclude_flags=("npc",)):
    """Per stat: count, min, median, max over weapons without an excluded flag; and per family min/max."""
    rows = [w for w in table if not any(w["flags"].get(f) for f in exclude_flags)]
    skip = set(fmap.get("summary", {}).get("numeric_stats_exclude", []))
    overall, by_family = {}, {}
    for stat in fmap["stats"]:
        if stat in skip:
            continue
        vals = [w["stats"][stat]["value"] for w in rows if numeric(w["stats"][stat]["value"])]
        if not vals:
            continue
        overall[stat] = {"n": len(vals), "of": len(rows), "min": min(vals), "median": statistics.median(vals), "max": max(vals)}
        fam = {}
        for w in rows:
            v = w["stats"][stat]["value"]
            if numeric(v):
                fam.setdefault(w["family"], []).append(v)
        by_family[stat] = {f: {"n": len(v), "min": min(v), "max": max(v)} for f, v in sorted(fam.items(), key=lambda kv: str(kv[0]))}
    return {"weapons": len(rows), "overall": overall, "by_family": by_family}


def _g(x):
    return "%g" % round(x, 4)


def markdown(summary, stats=None):
    lines = ["| Stat | Weapons with a value | Min | Median | Max |", "|---|---|---|---|---|"]
    for stat, s in summary["overall"].items():
        lines.append("| `%s` | %d of %d | %s | %s | %s |" % (stat, s["n"], s["of"], _g(s["min"]), _g(s["median"]), _g(s["max"])))
    if stats:
        fams = sorted({f for s in stats for f in summary["by_family"].get(s, {})}, key=str)
        lines += ["", "| Family | " + " | ".join("`%s`" % s for s in stats) + " |", "|---|" + "---|" * len(stats)]
        for f in fams:
            cells = []
            for s in stats:
                r = summary["by_family"].get(s, {}).get(f)
                cells.append("-" if not r else (_g(r["min"]) if r["min"] == r["max"] else "%s to %s" % (_g(r["min"]), _g(r["max"]))))
            lines.append("| `%s` | %s |" % (f, " | ".join(cells)))
    return "\n".join(lines)


# ---- commands ---------------------------------------------------------------------------------

def run_extractor(extractor, game, usmap, assets, fmap):
    os.makedirs(assets, exist_ok=True)
    cmd = shlex.split(extractor) + [game, usmap, assets] + list(fmap["extract"]["patterns"])
    rc = subprocess.call(cmd)
    # Exit 1 means some pattern matched nothing or an asset failed; the files that were written are still usable.
    if rc not in (0, 1):
        raise SystemExit("extractor failed with exit code %d" % rc)


def write_stats(table, out):
    with open(out, "w", encoding="utf-8") as f:
        json.dump({"generator": "tools/weapon-stats.py", "weapons": table}, f, indent=1, sort_keys=False)
        f.write("\n")


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("command", choices=["extract", "build", "summary", "run"])
    ap.add_argument("--map", default=DEFAULT_MAP)
    ap.add_argument("--extractor", help="command that runs tools/extract-data, e.g. 'ExtractData.exe' or 'dotnet run -c Release --project tools/extract-data --'")
    ap.add_argument("--game")
    ap.add_argument("--usmap")
    ap.add_argument("--assets", help="folder of extracted asset JSON")
    ap.add_argument("--out", default="weapon_stats.json")
    ap.add_argument("--stats", help="weapon_stats.json for summary")
    ap.add_argument("--columns", default="", help="comma list of stats for the per-family table")
    a = ap.parse_args(argv)
    fmap = load_map(a.map)

    if a.command in ("extract", "run"):
        if not (a.extractor and a.game and a.usmap and a.assets):
            ap.error("extract and run need --extractor, --game, --usmap and --assets")
        run_extractor(a.extractor, a.game, a.usmap, a.assets, fmap)
    if a.command in ("build", "run"):
        if not a.assets:
            ap.error("build needs --assets")
        table = build(a.assets, fmap)
        if not table:
            raise SystemExit("no weapons found in %s" % a.assets)
        write_stats(table, a.out)
        print("wrote %s: %d weapons, %d stats each" % (a.out, len(table), len(fmap["stats"])))
    if a.command in ("summary", "run"):
        path = a.stats or a.out
        with open(path, encoding="utf-8") as f:
            table = json.load(f)["weapons"]
        cols = [c for c in a.columns.split(",") if c]
        print(markdown(summarise(table, fmap), cols))
    return 0


if __name__ == "__main__":
    sys.exit(main())
