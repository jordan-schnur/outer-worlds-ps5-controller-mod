#!/usr/bin/env python3
"""Turns the two data assets extracted from the game's archives into ow2ds_data.lua.

    data-to-lua.py --triggers AdaptiveTriggerProfiles.json --lightbar ArkansasLightBar_DA.json -o ow2ds_data.lua

Input is CUE4Parse's JSON for a data asset: an array of exports, each with Type, Name and a
Properties object. Maps appear as arrays of {"Key": ..., "Value": ...} pairs, enums as strings
such as "EAdaptiveTriggerMode::Automatic", FColor as an object with R, G, B, A (possibly Hex),
and structs as nested objects. That description is from memory and unverified, so every reader
below accepts the alternatives it can think of (enum names with or without the prefix, or numbers;
maps as pair arrays or objects; a struct wrapped in {"Properties": ...}) and, when it still cannot
interpret something, stops with a message naming the field.

CUE4Parse leaves out properties that hold their default value, so a missing number is read as 0
and a missing enum as its first value. The output schema is described in docs/lua-mod.md.
The output is the player's own data from their own copy of the game: do not commit it.
Python 3, standard library only.
"""
import argparse
import json
import re
import sys

FORMAT = 1


class ConvError(Exception):
    """Raised with a message that names the field that could not be interpreted."""


# Enum values from the game's headers (ArkansasAdaptiveTriggers_enums.hpp, D11AdaptiveTriggers_enums.hpp,
# ArkansasLightBar_enums.hpp, Arkansas_enums.hpp).
TRIGGER_MODES = {"Disabled": 0, "Melee": 1, "Automatic": 2, "Burst": 3, "Charge": 4, "SemiAutomatic": 5, "BurstCharge": 6, "Custom": 7}
PROFILE_TYPES = {"None": 0, "SlopeFeedback": 1, "Feedback": 2, "Vibration": 3, "Weapon": 4, "MultiPositionFeedback": 5, "MultiPositionVibration": 6}
EFFECTS = {"Solid": 0, "TwoStateCycle": 1, "Rainbow": 2}
BAR_STATES = {"ZyraniumPoisoning": 0, "MedKit": 1, "TacticleTimeDilation": 2, "NRayScanner": 3, "ShieldProjector": 4, "ZyraniumProximity": 5}
DAMAGE_TYPES = {"Physical": 0, "Plasma": 1, "Shock": 2, "Corrosion": 3, "NRay": 4, "Frost": 5, "Count": 6, "Invalid": 7}

PROFILE_INTS = ["SlopeStartPos", "SlopeEndPos", "SlopeStartStrength", "SlopeEndStrength", "FeedbackPosition", "FeedbackStrength",
                "WeaponStartPos", "WeaponEndPos", "WeaponStrength", "VibrationPosition", "VibrationAmplitude", "VibrationFrequency",
                "MultiPosVibeFrequency", "Priority"]
PROFILE_MULTI = ["MultiPosFBStrengths", "MultiPosVibeAmplitudes"]


# -- helpers ----------------------------------------------------------------------------------------

def lookup(d, name):
    """Case-insensitive member of a dict, or None."""
    if not isinstance(d, dict):
        return None
    if name in d:
        return d[name]
    low = name.lower()
    for k, v in d.items():
        if isinstance(k, str) and k.lower() == low:
            return v
    return None


def has(d, name):
    return isinstance(d, dict) and any(isinstance(k, str) and k.lower() == name.lower() for k in d)


def unwrap(v):
    """A struct may arrive as {"Type": ..., "Properties": {...}}; use the properties."""
    if isinstance(v, dict) and isinstance(lookup(v, "Properties"), dict) and not has(v, "R"):
        return lookup(v, "Properties")
    return v


def to_int(v, path, default=0):
    if v is None:
        return default
    if isinstance(v, bool):
        raise ConvError("%s: expected a number, got a boolean" % path)
    if isinstance(v, int):
        return v
    if isinstance(v, float):
        if v == int(v):
            return int(v)
        raise ConvError("%s: expected an integer, got %r" % (path, v))
    if isinstance(v, str) and re.fullmatch(r"\s*-?\d+\s*", v):
        return int(v)
    raise ConvError("%s: expected an integer, got %r" % (path, v))


def to_float(v, path, default=0.0):
    if v is None:
        return default
    if isinstance(v, bool):
        raise ConvError("%s: expected a number, got a boolean" % path)
    if isinstance(v, (int, float)):
        return float(v)
    if isinstance(v, str):
        try:
            return float(v)
        except ValueError:
            pass
    raise ConvError("%s: expected a number, got %r" % (path, v))


def to_enum(v, table, enum_name, path, default=None):
    """An enum as its number: a number, a numeric string, "Enum::Name" or "Name"."""
    if v is None:
        if default is None:
            raise ConvError("%s: missing %s value" % (path, enum_name))
        return default
    if isinstance(v, bool):
        raise ConvError("%s: expected %s, got a boolean" % (path, enum_name))
    if isinstance(v, int):
        if v in table.values():
            return v
        raise ConvError("%s: %d is not a value of %s" % (path, v, enum_name))
    if isinstance(v, str):
        s = v.strip()
        if re.fullmatch(r"-?\d+", s):
            return to_enum(int(s), table, enum_name, path)
        name = s.split("::")[-1]
        name = re.sub(r"\s*\(.*\)$", "", name)  # "Automatic (2)"
        if name in table:
            return table[name]
    raise ConvError("%s: cannot interpret %r as %s (known: %s)" % (path, v, enum_name, ", ".join(table)))


def map_entries(v, path):
    """A TMap as a list of (key, value): an array of {Key, Value} pairs, or an object."""
    if v is None:
        return []
    if isinstance(v, list):
        out = []
        for i, e in enumerate(v):
            if not isinstance(e, dict) or not has(e, "Key") or not has(e, "Value"):
                raise ConvError("%s[%d]: expected an object with Key and Value, got %r" % (path, i, e))
            out.append((lookup(e, "Key"), lookup(e, "Value")))
        return out
    if isinstance(v, dict):
        if isinstance(lookup(v, "Properties"), dict) or has(v, "Keys"):
            raise ConvError("%s: expected a map as an array of Key/Value pairs or an object, got a struct" % path)
        return list(v.items())
    raise ConvError("%s: expected a map, got %r" % (path, v))


def find_export(doc, types, required, label):
    """The export whose Type is one of `types`, else the first that has the `required` property."""
    exports = doc
    if isinstance(doc, dict):
        exports = lookup(doc, "Exports") if isinstance(lookup(doc, "Exports"), list) else [doc]
    if not isinstance(exports, list):
        raise ConvError("%s: expected an array of exports" % label)
    for e in exports:
        if isinstance(e, dict) and lookup(e, "Type") in types and isinstance(lookup(e, "Properties"), dict):
            return lookup(e, "Properties")
    for e in exports:
        p = lookup(e, "Properties") if isinstance(e, dict) else None
        if isinstance(p, dict) and has(p, required):
            return p
    raise ConvError("%s: no export of type %s and none with a %s property" % (label, "/".join(types), required))


# -- values -----------------------------------------------------------------------------------------

def zone_value(z, path):
    z = unwrap(z)
    if isinstance(z, dict):
        z = lookup(z, "Value")
    return to_int(z, path)


def read_zones(v, name, path):
    """A fixed array of ten FClampedMultiPositionValue as a list of ten integers.

    CUE4Parse writes index 0 under the property name and the rest as "Name[1]" .. "Name[9]", each
    { "Value": n }. A JSON list under the name, or an object keyed by index, is accepted too. A zone
    that is not there is 0 (default values are left out)."""
    base = lookup(v, name)
    if isinstance(base, list):
        if len(base) > 10:
            raise ConvError("%s.%s: %d zones, expected ten" % (path, name, len(base)))
        zones = [zone_value(z, "%s.%s[%d]" % (path, name, i)) for i, z in enumerate(base)]
        return zones + [0] * (10 - len(zones))
    zones = []
    for i in range(10):
        z = base if i == 0 else lookup(v, "%s[%d]" % (name, i))
        zones.append(0 if z is None else zone_value(z, "%s.%s[%d]" % (path, name, i)))
    return zones


def read_profile(v, path):
    if v is None:
        return None
    v = unwrap(v)
    if not isinstance(v, dict):
        raise ConvError("%s: expected a profile object, got %r" % (path, v))
    p = {"ProfileType": to_enum(lookup(v, "ProfileType"), PROFILE_TYPES, "EAdaptiveTriggerProfileType", path + ".ProfileType", 0)}
    for f in PROFILE_INTS:
        p[f] = to_int(lookup(v, f), "%s.%s" % (path, f))
    for f in PROFILE_MULTI:
        p[f] = read_zones(v, f, path)
    return p


def read_weapon_profiles(v, path):
    v = unwrap(v)
    if not isinstance(v, dict):
        raise ConvError("%s: expected an object with MainFireProfile and AlternativeFireProfile, got %r" % (path, v))
    return {"MainFireProfile": read_profile(lookup(v, "MainFireProfile"), path + ".MainFireProfile"),
            "AlternativeFireProfile": read_profile(lookup(v, "AlternativeFireProfile"), path + ".AlternativeFireProfile")}


def read_colour(v, path):
    """An FColor as {"R", "G", "B"} integers 0-255."""
    v = unwrap(v)
    if isinstance(v, str):
        v = {"Hex": v}
    if not isinstance(v, dict):
        raise ConvError("%s: expected a colour object, got %r" % (path, v))
    if any(has(v, c) for c in "RGB"):
        out = {}
        raw = [lookup(v, c) for c in "RGB"]
        if any(isinstance(x, float) and x != int(x) for x in raw):
            raise ConvError("%s: the channels look like a linear colour (fractions); expected an FColor with integers 0-255, got %r" % (path, v))
        for c, x in zip("RGB", raw):
            n = to_int(x, "%s.%s" % (path, c))
            if not 0 <= n <= 255:
                raise ConvError("%s.%s: %d is outside 0-255" % (path, c, n))
            out[c] = n
        return out
    h = lookup(v, "Hex")
    if isinstance(h, str):
        m = re.fullmatch(r"#?([0-9a-fA-F]{6})([0-9a-fA-F]{2})?", h.strip())
        if m:
            x = m.group(1)
            return {"R": int(x[0:2], 16), "G": int(x[2:4], 16), "B": int(x[4:6], 16)}
        raise ConvError("%s.Hex: cannot interpret %r as RRGGBB or RRGGBBAA" % (path, h))
    raise ConvError("%s: no R, G, B and no Hex in %r" % (path, v))


def read_loc_key(k, path):
    """An FLocString key as (StringTableID, StringID). The table name is not kept: at runtime it cannot be matched."""
    k = unwrap(k)
    if isinstance(k, dict):
        if has(k, "Key") and not has(k, "StringID"):  # a pair nested one level deep
            return read_loc_key(lookup(k, "Key"), path)
        tid, sid = lookup(k, "StringTableID"), lookup(k, "StringID")
        if tid is None and sid is None:
            raise ConvError("%s: no StringTableID and no StringID in %r" % (path, k))
        return to_int(tid, path + ".StringTableID"), to_int(sid, path + ".StringID")
    if isinstance(k, str):
        m = re.search(r"(\d+)\s*[:/,]\s*(\d+)\s*$", k)
        if m:
            return int(m.group(1)), int(m.group(2))
    raise ConvError("%s: cannot interpret %r as an FLocString (expected StringTableID and StringID)" % (path, k))


# -- the two assets ---------------------------------------------------------------------------------

def convert_triggers(doc):
    props = find_export(doc, ("AdaptiveTriggerDataAsset",), "CommonWeaponTriggerProfiles", "triggers")
    common = {}
    for k, v in map_entries(lookup(props, "CommonWeaponTriggerProfiles"), "CommonWeaponTriggerProfiles"):
        num = to_enum(unwrap(k) if not isinstance(k, dict) else lookup(k, "Value"), TRIGGER_MODES, "EAdaptiveTriggerMode", "CommonWeaponTriggerProfiles key")
        common[num] = read_weapon_profiles(v, "CommonWeaponTriggerProfiles[%d]" % num)
    custom = []
    for i, (k, v) in enumerate(map_entries(lookup(props, "CustomWeaponTriggerProfiles"), "CustomWeaponTriggerProfiles")):
        tid, sid = read_loc_key(k, "CustomWeaponTriggerProfiles[%d].Key" % i)
        entry = read_weapon_profiles(v, "CustomWeaponTriggerProfiles[%d].Value" % i)
        entry["StringTableID"], entry["StringID"] = tid, sid
        custom.append(entry)
    return {"common": common, "custom": custom}


def convert_lightbar(doc):
    props = find_export(doc, ("ArkansasLightBarData",), "LightBarStates", "lightbar")
    out = {"LightBarStates": {}, "DamageLightBarData": {}}
    if lookup(props, "DefaultColour") is not None:
        out["DefaultColour"] = read_colour(lookup(props, "DefaultColour"), "DefaultColour")
    for k, v in map_entries(lookup(props, "LightBarStates"), "LightBarStates"):
        num = to_enum(unwrap(k) if not isinstance(k, dict) else lookup(k, "Value"), BAR_STATES, "ELightBarStateName", "LightBarStates key")
        path = "LightBarStates[%d]" % num
        s = unwrap(v)
        if not isinstance(s, dict):
            raise ConvError("%s: expected a state object, got %r" % (path, s))
        state = {"PresentationEffect": to_enum(lookup(s, "PresentationEffect"), EFFECTS, "ELightBarEffectType", path + ".PresentationEffect", 0),
                 "ColorCycleDuration": to_float(lookup(s, "ColorCycleDuration"), path + ".ColorCycleDuration")}
        for c in ("BaseColour", "SecondaryColour"):
            if lookup(s, c) is not None:
                state[c] = read_colour(lookup(s, c), "%s.%s" % (path, c))
        out["LightBarStates"][num] = state
    for k, v in map_entries(lookup(props, "DamageLightBarData"), "DamageLightBarData"):
        num = to_enum(unwrap(k) if not isinstance(k, dict) else lookup(k, "Value"), DAMAGE_TYPES, "EIndianaDamageType", "DamageLightBarData key")
        out["DamageLightBarData"][num] = read_colour(v, "DamageLightBarData[%d]" % num)
    return out


# -- Lua output -------------------------------------------------------------------------------------

_IDENT = re.compile(r"^[A-Za-z_][A-Za-z0-9_]*$")


def lua_value(v, indent=0):
    pad = "  " * indent
    if isinstance(v, bool):
        return "true" if v else "false"
    if isinstance(v, int):
        return str(v)
    if isinstance(v, float):
        return repr(v)
    if isinstance(v, str):
        return json.dumps(v)
    if isinstance(v, list):
        if not v:
            return "{}"
        inner = ",\n".join("%s  %s" % (pad, lua_value(x, indent + 1)) for x in v)
        return "{\n%s,\n%s}" % (inner, pad)
    if isinstance(v, dict):
        if not v:
            return "{}"
        simple = all(not isinstance(x, (dict, list)) for x in v.values())
        items = []
        for k in sorted((x for x in v if v[x] is not None), key=lambda x: (isinstance(x, str), x)):
            key = "[%d]" % k if isinstance(k, int) else (k if _IDENT.match(k) else "[%s]" % json.dumps(k))
            items.append("%s = %s" % (key, lua_value(v[k], indent + 1)))
        if simple and len(items) <= 4:
            return "{ " + ", ".join(items) + " }"
        return "{\n" + ",\n".join("%s  %s" % (pad, i) for i in items) + ",\n%s}" % pad
    raise ConvError("cannot write %r as Lua" % (v,))


def to_lua(triggers, lightbar, sources):
    data = {"format": FORMAT}
    if triggers is not None:
        data["triggers"] = triggers
    if lightbar is not None:
        data["lightbar"] = lightbar
    head = ("-- ow2ds_data.lua, generated by tools/data-to-lua.py from %s.\n"
            "-- This is data from the player's own copy of the game: do not commit or share it.\n" % ", ".join(sources))
    return head + "return " + lua_value(data) + "\n"


def load_json(path):
    try:
        with open(path, "r", encoding="utf-8-sig") as f:
            return json.load(f)
    except OSError as e:
        raise ConvError("%s: cannot read: %s" % (path, e))
    except ValueError as e:
        raise ConvError("%s: not valid JSON: %s" % (path, e))


def main(argv=None):
    ap = argparse.ArgumentParser(description="Convert the extracted trigger and light bar data assets into ow2ds_data.lua")
    ap.add_argument("--triggers", help="JSON of the AdaptiveTriggerProfiles asset")
    ap.add_argument("--lightbar", help="JSON of the ArkansasLightBar_DA asset")
    ap.add_argument("-o", "--output", default="ow2ds_data.lua")
    args = ap.parse_args(argv)
    if not args.triggers and not args.lightbar:
        ap.error("give at least one of --triggers and --lightbar")
    try:
        triggers = lightbar = None
        sources = []
        if args.triggers:
            triggers = convert_triggers(load_json(args.triggers)); sources.append(args.triggers.replace("\\", "/").split("/")[-1])
        if args.lightbar:
            lightbar = convert_lightbar(load_json(args.lightbar)); sources.append(args.lightbar.replace("\\", "/").split("/")[-1])
        text = to_lua(triggers, lightbar, sources)
    except ConvError as e:
        print("data-to-lua: " + str(e), file=sys.stderr)
        return 1
    with open(args.output, "w", encoding="utf-8", newline="\n") as f:
        f.write(text)
    if triggers is not None:
        print("triggers: %d common, %d custom entries" % (len(triggers["common"]), len(triggers["custom"])))
    if lightbar is not None:
        print("lightbar: %d states, %d damage colours" % (len(lightbar["LightBarStates"]), len(lightbar["DamageLightBarData"])))
    print("wrote " + args.output)
    return 0


if __name__ == "__main__":
    sys.exit(main())
