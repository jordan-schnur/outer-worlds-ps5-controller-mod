#!/usr/bin/env python3
"""Per-weapon trigger feel from a game's weapon stats: a fixed formula, no judgement at run time.

    trigger-feel.py build --stats weapon_stats.json -o ow2ds_feel.lua [--params FILE]
    trigger-feel.py summary --stats weapon_stats.json [--params FILE]
    trigger-feel.py line --stats weapon_stats.json --fire-mode Automatic --shot-interval 0.133 \\
        [--damage 29] [--pellets 1] [--recoil 1.5] [--weight 5] [--burst-count N] [--charge S] [--swing S]

`build` writes the table the Lua mod loads (beside ow2ds_data.lua) and prints the summary. `summary`
prints, per weapon family, the minimum, median and maximum of every number produced. `line` places
one made-up weapon among the game's weapons and prints the `triggerfeel` arguments for it, to try on
the pad with `ow2ds_tool trigger-feel`.

The formula is in docs/trigger-feel.md. Its constants, and everything specific to one game (which
stats fields to read, fire-mode names, which weapons to leave out), are in trigger-feel-params.json;
this file holds no game's names. The input is the stats file tools/weapon-stats.py writes:
{"weapons": [{"family", "tier", "flags", "name": {"string_table_id", "string_id"},
"stats": {name: {"value": v}}}]}, where a stat may also be a bare value and any stat may be missing.
The output comes from the player's own copy of the game: keep it local, never commit it.
Python 3, standard library only.
"""
import argparse
import json
import math
import os
import statistics
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
DEFAULT_PARAMS = os.path.join(HERE, "trigger-feel-params.json")
FORMAT = 1

# The DLL's own limits (core/include/ow2ds/trigger_feel_tuning.h, command.cpp). Every output is
# bounded to these, so a bad stat or override can only reach the edge of what the DLL accepts.
BOUNDS = {
    "interval": (0, 10000), "count": (0, 20), "charge": (0, 30000),
    "amp": (1, 6), "freq": (1, 255), "kick_ms": (34, 100),
    "strength": (1, 8), "start": (2, 7), "end": (3, 8),
}
MELEE_MAX_STRENGTH = 4  # kMaxHeldStrength: a held resistance tires the finger
SHAPES = ("semiautomatic", "automatic", "burst", "charge", "burstcharge", "melee")
FIELDS = ["mode", "interval", "count", "charge", "amp", "freq", "kick_ms", "strength", "start", "end"]


def load_json(path):
    with open(path, encoding="utf-8") as f:
        return json.load(f)


# Larger than any stat a game could mean; past it a value is nonsense and is dropped.
MAX_STAT = 1e9


def number(v):
    if isinstance(v, bool) or not isinstance(v, (int, float)) or v != v or abs(v) > MAX_STAT:
        return None
    return v


def stat(w, names):
    """The first of `names` the weapon has, as its plain value; None when none is present."""
    return stat_and_assumed(w, names)[0]


def stat_and_assumed(w, names):
    """(value, assumed): assumed when the stats file filled the value by inference rather than
    reading it from the game's data (its source says assumed_default)."""
    stats = w.get("stats") if isinstance(w.get("stats"), dict) else {}
    for n in [names] if isinstance(names, str) else names:
        v = stats.get(n)
        assumed = False
        if isinstance(v, dict):
            src = v.get("source")
            assumed = isinstance(src, dict) and bool(src.get("assumed_default"))
            v = v.get("value")
        if v is not None:
            return v, assumed
    return None, False


def key_of(w):
    name = w.get("name") if isinstance(w.get("name"), dict) else {}
    tid, sid = name.get("string_table_id"), name.get("string_id")
    ok = lambda v: isinstance(v, int) and not isinstance(v, bool) and v >= 0
    if ok(tid) and ok(sid):
        return "%d:%d" % (tid, sid)
    return None


def inputs(w, game):
    """A weapon's stats in the formula's own terms; anything missing or nonsensical is None."""
    s = game["stats"]
    fm, mode_assumed = stat_and_assumed(w, s["fire_mode"])
    # An inferred value is used for this weapon but never ranks the others.
    ranked_assumed = {n for n, f in (("damage_per_shot", "damage"), ("recoil", "recoil"), ("weight", "weight"),
                                     ("shot_interval", "shot_interval_s")) if stat_and_assumed(w, s[f])[1]}
    mode = game["fire_modes"].get(fm) if isinstance(fm, str) else None
    shot = number(stat(w, s["shot_interval_s"]))
    count = number(stat(w, s["burst_count"]))
    burst = number(stat(w, s["burst_duration_s"]))
    charge = number(stat(w, s["charge_s"]))
    damage = number(stat(w, s["damage"]))
    pellets = number(stat(w, s["pellets"]))
    swing = number(stat(w, s["melee_swing_s"]))
    out = {
        "mode": mode,
        "shot_interval": shot if shot and shot > 0 else None,
        "burst_count": int(count) if count and count >= 1 else None,
        "burst_duration": burst if burst and burst > 0 else None,
        "charge": charge if charge and charge > 0 else None,
        "damage_per_shot": damage * (pellets if pellets and pellets >= 1 else 1) if damage and damage > 0 else None,
        "recoil": positive(number(stat(w, s["recoil"]))),
        "weight": positive(number(stat(w, s["weight"]))),
        "melee_swing": swing if swing and swing > 0 else None,
        "mode_assumed": mode_assumed and mode is not None,
        "unranked": ranked_assumed,
    }
    # No fire mode but a swing: a melee weapon.
    if mode is None and out["melee_swing"] is not None:
        out["mode"] = "melee"
    return out


def positive(v):
    return v if v is not None and v > 0 else None


def percentile(value, population):
    """Mid-rank percentile of value in population, 0-1. Ties share the middle of their run, so a
    stat every weapon has the same value of says nothing (0.5)."""
    if value is None or not population:
        return None
    below = sum(1 for p in population if p < value)
    equal = sum(1 for p in population if p == value)
    return (below + 0.5 * equal) / len(population)


def weighted(qs, weights):
    num = den = 0.0
    for name, wt in weights.items():
        q = qs.get(name)
        if q is not None and wt > 0:
            num += wt * q
            den += wt
    return num / den if den > 0 else 0.5


def curve(knots, q):
    """Piecewise linear through knots [[q, value], ...], flat past the ends."""
    knots = sorted(knots)
    if q <= knots[0][0]:
        return float(knots[0][1])
    for (q0, v0), (q1, v1) in zip(knots, knots[1:]):
        if q <= q1:
            return v0 + (v1 - v0) * (q - q0) / (q1 - q0) if q1 > q0 else float(v1)
    return float(knots[-1][1])


def rint(x):
    return int(math.floor(x + 0.5))


def clamp(name, v):
    lo, hi = BOUNDS[name]
    return max(lo, min(hi, int(v)))


def ms(seconds, limit):
    return rint(min(seconds * 1000, limit)) if seconds else 0


def eligible(weapons, game):
    flags = game.get("exclude_flags", [])
    weapons = [w for w in weapons if isinstance(w, dict)]
    return [w for w in weapons if not any((w.get("flags") if isinstance(w.get("flags"), dict) else {}).get(f) for f in flags)]


def populations(rows):
    """Each stat's values over the weapons that have it, ranged guns and melee apart."""
    guns = [r for r in rows if r["in"]["mode"] not in (None, "melee")]
    melee = [r for r in rows if r["in"]["mode"] == "melee"]
    pop = {}
    for name in ("damage_per_shot", "recoil", "weight", "shot_interval"):
        pop[name] = [r["in"][name] for r in guns if r["in"][name] is not None and name not in r["in"]["unranked"]]
    pop["melee_swing"] = [r["in"]["melee_swing"] for r in melee]
    return pop


def feel(i, pop, formula):
    """The trigger program's numbers for one weapon's inputs, before bounds and overrides."""
    mode = i["mode"]
    out = {"mode": mode, "interval": 0, "count": 0, "charge": 0, "amp": 0, "freq": 0,
           "kick_ms": 0, "strength": 0, "start": 0, "end": 0, "heft": None, "punch": None}
    if mode == "melee":
        q = percentile(i["melee_swing"], pop["melee_swing"])
        out["heft"] = q if q is not None else 0.5
        out["strength"] = min(MELEE_MAX_STRENGTH, rint(curve(formula["melee_strength"], out["heft"])))
        return out
    qs = {n: percentile(i[n], pop[n]) for n in ("damage_per_shot", "recoil", "weight", "shot_interval")}
    heft = weighted(qs, formula["heft"]["weights"])
    punch = weighted(qs, formula["punch"]["weights"])
    out["heft"], out["punch"] = heft, punch
    out["interval"] = ms(i["shot_interval"], formula["max_interval_ms"])
    if mode in ("burst", "burstcharge"):
        out["count"] = i["burst_count"] or 0
        if out["count"] and i["burst_duration"]:
            out["interval"] = ms(i["burst_duration"] / out["count"], formula["max_interval_ms"])
    if mode in ("charge", "burstcharge"):
        out["charge"] = ms(i["charge"], formula["max_charge_ms"])
    out["strength"] = rint(curve(formula["break_strength"], heft))
    out["start"] = rint(curve(formula["break_start"], heft))
    out["end"] = out["start"] + int(formula["break_length"])
    out["amp"] = rint(curve(formula["kick_amplitude"], punch))
    out["freq"] = rint(curve(formula["kick_frequency"], punch))
    out["kick_ms"] = rint(curve(formula["kick_ms"], punch))
    return out


def bound(row):
    """The DLL's limits on a finished row, whatever an override put there. 0 keeps its meaning of
    'use the DLL's default'; anything that is not a number becomes 0."""
    if row.get("mode") not in SHAPES:
        row["mode"] = "semiautomatic"
    for name in BOUNDS:
        v = number(row.get(name))
        row[name] = clamp(name, rint(v)) if v else 0
    if row["mode"] == "melee":
        row["strength"] = min(MELEE_MAX_STRENGTH, row["strength"]) if row["strength"] else 0
        for name in ("amp", "freq", "kick_ms", "start", "end"):
            row[name] = 0
        return row
    if row["start"]:
        row["end"] = max(row["start"] + 1, min(8, row["end"] or row["start"] + 2))
    elif row["end"]:
        row["end"] = 0  # an end without a start keeps the base's zones
    return row


def build(weapons, params, probe=None):
    """Rows for every weapon the formula can place: {key, family, tier, fields..., heft, punch}.
    Returns (rows, skipped) where skipped counts weapons with neither a fire mode nor melee stats.
    A probe (a made-up weapon) is placed among the weapons without joining their ranges."""
    game, formula = params["game"], params["formula"]
    rows = [{"w": w, "in": inputs(w, game)} for w in eligible(weapons, game)]
    pop = populations(rows)
    if probe is not None:
        rows = [{"w": probe, "in": inputs(probe, game)}]
    out, skipped = [], 0
    for r in rows:
        if r["in"]["mode"] is None:
            skipped += 1
            continue
        f = feel(r["in"], pop, formula)
        f.update(key=key_of(r["w"]), family=r["w"].get("family"), tier=r["w"].get("tier"), cls=r["w"].get("class"),
                 assumed=r["in"]["mode_assumed"])
        out.append(bound(f))
    return out, skipped


def by_key(rows, params):
    """One row per display-name id, chosen by tier order; then the overrides. Rows without a key
    cannot be looked up in game and are left out. Returns (table, conflicts)."""
    order = params["game"].get("tier_order", [])
    rank = {t: i for i, t in enumerate(order)}
    table, conflicts = {}, []
    for r in sorted(rows, key=lambda r: (rank.get(r["tier"], len(order)), r.get("cls") or "")):
        k = r["key"]
        if k is None:
            continue
        if k in table:
            if any(table[k][f] != r[f] for f in FIELDS):
                conflicts.append(k)
            continue
        table[k] = dict(r)
    for k, o in (params.get("overrides") or {}).items():
        if k in table and isinstance(o, dict):
            table[k].update({f: v for f, v in o.items() if f in FIELDS})
            bound(table[k])
    return table, sorted(set(conflicts))


def lua_value(v):
    if isinstance(v, str):
        # Only printable ASCII inside the quotes: JSON's \uXXXX is not a Lua escape.
        return '"' + "".join(c if 32 <= ord(c) < 127 and c not in '"\\' else "?" for c in v) + '"'
    if isinstance(v, bool):
        return "true" if v else "false"
    if v is None:
        return "nil"
    return str(int(v))


def to_lua(table, game_name):
    lines = ["-- Generated by tools/trigger-feel.py from this machine's copy of %s. Do not commit." % game_name,
             "return {", "  format = %d," % FORMAT, "  weapons = {"]
    for k in sorted(table, key=lambda k: tuple(int(p) for p in k.split(":"))):
        r = table[k]
        parts = ["%s = %s" % (f if f != "end" else '["end"]', lua_value(r[f])) for f in FIELDS]
        parts.append("family = %s" % lua_value(r.get("family")))
        if r.get("assumed"):
            parts.append("mode_assumed = true")
        lines.append('    ["%s"] = { %s },' % (k, ", ".join(parts)))
    lines += ["  },", "}", ""]
    return "\n".join(lines)


def summary(rows):
    """Per family and fire shape: n, then min/median/max of each number."""
    groups = {}
    for r in rows:
        shape = r["mode"] + ("*" if r.get("assumed") else "")
        groups.setdefault((r["family"] or "?", shape), []).append(r)
    cols = ["interval", "count", "charge", "strength", "start", "end", "amp", "freq", "kick_ms"]
    head = "%-28s %-13s %3s  " % ("family", "shape", "n") + "  ".join("%-11s" % c for c in cols)
    out = [head, "-" * len(head)]
    for (fam, mode), rs in sorted(groups.items()):
        cells = []
        for c in cols:
            xs = sorted(r[c] for r in rs)
            lo, med, hi = xs[0], statistics.median(xs), xs[-1]
            cells.append("%-11s" % (str(lo) if lo == hi else "%s/%s/%s" % (lo, fmt(med), hi)))
        out.append("%-28s %-13s %3d  " % (fam[:28], mode, len(rs)) + "  ".join(cells))
    return "\n".join(out)


def fmt(x):
    return str(int(x)) if float(x).is_integer() else "%.1f" % x


def triggerfeel_args(r):
    return " ".join(str(r[f]) for f in FIELDS)


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    sub = ap.add_subparsers(dest="cmd", required=True)
    for name in ("build", "summary", "line"):
        p = sub.add_parser(name)
        p.add_argument("--stats", required=True)
        p.add_argument("--params", default=DEFAULT_PARAMS)
        if name == "build":
            p.add_argument("-o", "--out", required=True)
        if name == "line":
            p.add_argument("--fire-mode", required=True, help="a fire-mode name as the stats file spells it, or melee")
            for opt in ("shot-interval", "damage", "pellets", "recoil", "weight", "burst-count", "burst-duration", "charge", "swing"):
                p.add_argument("--" + opt, type=float)
    a = ap.parse_args(argv)
    params = load_json(a.params)
    data = load_json(a.stats)
    weapons = data.get("weapons") if isinstance(data, dict) else data
    if not isinstance(weapons, list):
        sys.exit("trigger-feel: %s has no weapons list" % a.stats)
    rows, skipped = build(weapons, params)

    if a.cmd == "line":
        return print_line(a, weapons, params)
    table, conflicts = by_key(rows, params)
    if a.cmd == "build":
        with open(a.out, "w", encoding="utf-8") as f:
            f.write(to_lua(table, params["game"].get("name", "the game")))
        print("wrote %d weapons to %s" % (len(table), a.out))
    print(summary(rows))
    print("\n* the stats file inferred this fire mode (assumed_default); in game the live FireMode read decides the shape")
    print("%d weapons placed, %d without a fire mode or melee stats, %d display names, %d names whose classes differ (the first by tier order is kept)"
          % (len(rows), skipped, len(table), len(conflicts)))
    return 0


def print_line(a, weapons, params):
    game = params["game"]
    s = game["stats"]
    first = lambda n: n if isinstance(n, str) else n[0]
    stats = {first(s["fire_mode"]): a.fire_mode}
    for opt, field in (("shot_interval", "shot_interval_s"), ("damage", "damage"), ("pellets", "pellets"),
                       ("recoil", "recoil"), ("weight", "weight"), ("burst_count", "burst_count"),
                       ("burst_duration", "burst_duration_s"), ("charge", "charge_s"), ("swing", "melee_swing_s")):
        v = getattr(a, opt)
        if v is not None:
            stats[first(s[field])] = v
    probe = {"family": "(made up)", "tier": None, "flags": {}, "name": {}, "stats": stats}
    if a.fire_mode == "melee":
        stats[first(s["fire_mode"])] = None
        if a.swing is None:
            sys.exit("trigger-feel: a melee weapon needs --swing")
    rows, _ = build(weapons, params, probe)
    mine = [r for r in rows if r["family"] == "(made up)"]
    if not mine:
        sys.exit("trigger-feel: the fire mode %r is not one the params map" % a.fire_mode)
    r = mine[0]
    print("heft %.2f, punch %s" % (r["heft"], "-" if r["punch"] is None else "%.2f" % r["punch"]))
    print("ow2ds_tool trigger-feel " + triggerfeel_args(r))
    return 0


if __name__ == "__main__":
    sys.exit(main())
