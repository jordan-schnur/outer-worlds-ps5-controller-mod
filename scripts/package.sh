#!/bin/sh
# Builds dist/OW2DualSense-<version>.zip from a finished Windows build.
#
#   scripts/package.sh [build dir] [--menu-pak DIR]   default build dir: build/win
#   scripts/package.sh --self-test     check the zip layout against a fake tree
#
# --menu-pak DIR adds the menu pak tools/menu-pak.py built into DIR: the three
# z_OW2DualSense_P files and the .json that records their hashes and the game
# build. It is the one thing from the game a release carries (AGENTS.md, "Game
# files"); without the option the zip has no pak.
#
# The zip is meant to be unzipped over the game's root folder
# (steamapps/common/TheOuterWorlds2/).
set -eu

ROOT=$(cd "$(dirname "$0")/.." && pwd)

# Where the UE4SS mods folder sits, relative to the game root. UE4SS releases
# differ: current ones use Win64/ue4ss/Mods, older ones use Win64/Mods. Change
# this (or set UE4SS_MODS_DIR in the environment) to match the UE4SS build the
# players are told to install.
UE4SS_MODS_DIR="${UE4SS_MODS_DIR:-Arkansas/Binaries/Win64/ue4ss/Mods}"

GAME_BIN_DIR="Arkansas/Binaries/Win64"
MOD_NAME="OW2DualSense"
# The game mounts every container under Content/Paks; ~mods is the usual folder for mod paks, and the
# _P suffix makes ours win over the game's own copies of the two assets it edits.
MENU_PAK_DIR="Arkansas/Content/Paks/~mods"
MENU_PAK="z_OW2DualSense_P"

die() {
    echo "package.sh: $*" >&2
    exit 1
}

need_file() {
    [ -f "$1" ] || die "missing input: $1 ($2)"
}

# Prefers zip/unzip; Git Bash on a Windows runner has neither, so fall back to
# Python's zipfile module.
PYTHON=
find_python() {
    for p in python3 python; do
        if command -v "$p" >/dev/null 2>&1; then
            PYTHON=$p
            return 0
        fi
    done
    return 1
}

make_zip() { # make_zip <zip path> <dir to zip from>; entries are sorted, no directory entries
    out=$1
    dir=$2
    if command -v zip >/dev/null 2>&1; then
        (cd "$dir" && find . -type f | sed 's|^\./||' | LC_ALL=C sort | zip -q -X -D "$out" -@)
    elif find_python; then
        "$PYTHON" -c '
import os, sys, zipfile
out, root = sys.argv[1], sys.argv[2]
names = []
for d, _, fs in os.walk(root):
    for f in fs:
        names.append(os.path.relpath(os.path.join(d, f), root).replace(os.sep, "/"))
with zipfile.ZipFile(out, "w", zipfile.ZIP_DEFLATED) as z:
    for n in sorted(names):
        z.write(os.path.join(root, n), n)
' "$out" "$dir"
    else
        die "need zip, or python3/python, to create the archive"
    fi
}

list_zip() { # list_zip <zip path>; one entry per line, sorted
    if command -v unzip >/dev/null 2>&1; then
        unzip -Z1 "$1" | LC_ALL=C sort
    elif find_python; then
        "$PYTHON" -c '
import sys, zipfile
for n in sorted(zipfile.ZipFile(sys.argv[1]).namelist()):
    print(n)
' "$1"
    else
        die "need unzip, or python3/python, to list the archive"
    fi
}

# check_menu_pak <dir>: the four files are there and the three containers match the hashes the
# build recorded, so a stale or half-copied pak cannot ship.
check_menu_pak() {
    for ext in pak utoc ucas json; do
        need_file "$1/$MENU_PAK.$ext" "build the menu pak with tools/menu-pak.py"
    done
    find_python || die "need python3/python to check the menu pak's hashes"
    "$PYTHON" -c '
import hashlib, json, os, sys
d, name = sys.argv[1], sys.argv[2]
st = json.load(open(os.path.join(d, name + ".json")))
if not str(st.get("game_build", "")).isdigit():
    sys.exit("menu pak: %s.json has no game_build" % name)
for ext in ("pak", "utoc", "ucas"):
    f = name + "." + ext
    h = hashlib.sha256(open(os.path.join(d, f), "rb").read()).hexdigest()
    if st.get("files", {}).get(f) != h:
        sys.exit("menu pak: %s does not match the hash in %s.json" % (f, name))
' "$1" "$MENU_PAK" || die "menu pak in $1 failed its check"
}

read_version() { # read_version <CMakeLists.txt>
    need_file "$1" "the project version is read from it"
    v=$(sed -n 's/^project([^)]*VERSION[[:space:]]*\([0-9][0-9.]*\).*/\1/p' "$1" | head -n 1)
    [ -n "$v" ] || die "no project(... VERSION x.y.z ...) line in $1"
    echo "$v"
}

# build_zip <build dir> <lua mod dir> <version> <output dir> [menu pak dir]
build_zip() {
    build=$1
    lua_mod=$2
    version=$3
    outdir=$4
    menu_pak=${5:-}

    need_file "$build/xinput1_4.dll" "build the Windows DLL first"
    need_file "$build/ow2ds_tool.exe" "build the Windows tool first"
    [ -d "$lua_mod" ] || die "missing input: $lua_mod (the UE4SS Lua mod folder)"
    need_file "$lua_mod/enabled.txt" "UE4SS only loads a mod folder that has it"
    need_file "$lua_mod/Scripts/main.lua" "the Lua mod entry point"
    [ -z "$menu_pak" ] || check_menu_pak "$menu_pak"

    stage=$(mktemp -d "${TMPDIR:-/tmp}/ow2ds-package.XXXXXX")
    trap 'rm -rf "$stage"' EXIT

    mkdir -p "$stage/$GAME_BIN_DIR" "$stage/$UE4SS_MODS_DIR"
    cp "$build/xinput1_4.dll" "$build/ow2ds_tool.exe" "$stage/$GAME_BIN_DIR/"
    cp -R "$lua_mod" "$stage/$UE4SS_MODS_DIR/$MOD_NAME"
    if [ -n "$menu_pak" ]; then
        mkdir -p "$stage/$MENU_PAK_DIR"
        for ext in pak utoc ucas json; do cp "$menu_pak/$MENU_PAK.$ext" "$stage/$MENU_PAK_DIR/"; done
    fi
    # The installer sits at the zip's root so a player can unzip anywhere and
    # double-click it.
    cp "$ROOT/scripts/install.ps1" "$ROOT/scripts/install.cmd" "$ROOT/scripts/uninstall.cmd" "$stage/"
    # Editor droppings from a developer's machine must not ship.
    find "$stage" \( -name .DS_Store -o -name '*.swp' \) -exec rm -f {} +

    cat >"$stage/OW2DualSense-README.txt" <<EOF
OW2 DualSense $version

Native PS5 DualSense support for The Outer Worlds 2 (PC, Steam).

To install: unzip this archive anywhere, close the game, and double-click
install.cmd. It finds the game through Steam, copies the mod in, and sets
up UE4SS if it is missing. uninstall.cmd removes the mod again.

To install by hand instead, unzip over the game's root folder, the one
that holds the "Arkansas" folder. Full instructions, the config keys and
troubleshooting are in docs/install.md of the project:
https://github.com/jordan-schnur/outer-worlds-ps5-controller-mod

Before you start the game: turn off Steam Input for it (game Properties,
Controller, "Disable Steam Input") and close DSX.

To uninstall by hand, delete these (all under Arkansas/Binaries/Win64):
  xinput1_4.dll
  ow2ds_tool.exe
  ow2ds.ini
  ow2ds.log
  the OW2DualSense mod folder, inside the UE4SS Mods folder
    ($UE4SS_MODS_DIR/$MOD_NAME)
and, if this release has the in-game menu rows, the four $MENU_PAK files
in $MENU_PAK_DIR.
EOF

    mkdir -p "$outdir"
    zip_path="$outdir/$MOD_NAME-$version.zip"
    rm -f "$zip_path"
    make_zip "$zip_path" "$stage"
    echo "$zip_path"
    trap - EXIT
    rm -rf "$stage"
}

self_test() {
    tmp=$(mktemp -d "${TMPDIR:-/tmp}/ow2ds-package-test.XXXXXX")
    trap 'rm -rf "$tmp"' EXIT

    # Empty files at the expected paths, plus files that must be left out.
    fake_build="$tmp/build"
    fake_lua="$tmp/lua/OW2DualSense"
    mkdir -p "$fake_build/tests" "$fake_lua/Scripts/ow2ds" "$tmp/lua/tests" "$tmp/.recon"
    : >"$fake_build/xinput1_4.dll"
    : >"$fake_build/ow2ds_tool.exe"
    : >"$fake_build/ow2ds_tests.exe"
    : >"$fake_build/CMakeCache.txt"
    : >"$fake_build/ow2ds.ini"
    : >"$fake_build/tests/leftover.txt"
    : >"$fake_lua/enabled.txt"
    : >"$fake_lua/Scripts/main.lua"
    : >"$fake_lua/Scripts/config.lua"
    : >"$fake_lua/Scripts/ow2ds/util.lua"
    : >"$fake_lua/.DS_Store"
    : >"$tmp/lua/tests/test_util.lua"
    : >"$tmp/.recon/strings.txt"

    out="$tmp/dist"
    zip_path=$(build_zip "$fake_build" "$fake_lua" 9.8.7 "$out") || die "self-test: build_zip failed"
    [ "$zip_path" = "$out/OW2DualSense-9.8.7.zip" ] || die "self-test: unexpected zip name $zip_path"

    expected="$tmp/expected.txt"
    mods="$UE4SS_MODS_DIR/$MOD_NAME"
    {
        echo "$GAME_BIN_DIR/ow2ds_tool.exe"
        echo "$GAME_BIN_DIR/xinput1_4.dll"
        echo "$mods/Scripts/config.lua"
        echo "$mods/Scripts/main.lua"
        echo "$mods/Scripts/ow2ds/util.lua"
        echo "$mods/enabled.txt"
        echo "$MOD_NAME-README.txt"
        echo "install.cmd"
        echo "install.ps1"
        echo "uninstall.cmd"
    } | LC_ALL=C sort >"$expected"
    list_zip "$zip_path" >"$tmp/actual.txt"
    if ! diff "$expected" "$tmp/actual.txt" >"$tmp/diff.txt"; then
        cat "$tmp/diff.txt" >&2
        die "self-test: zip listing differs from the expected layout (< expected, > actual)"
    fi

    # Each required input, missing, must fail and name the file.
    for missing in xinput1_4.dll ow2ds_tool.exe; do
        mv "$fake_build/$missing" "$tmp/held"
        rc=0
        (build_zip "$fake_build" "$fake_lua" 9.8.7 "$tmp/dist2") >/dev/null 2>"$tmp/err.txt" || rc=$?
        mv "$tmp/held" "$fake_build/$missing"
        [ "$rc" -ne 0 ] || die "self-test: packaging succeeded without $missing"
        grep -q "$missing" "$tmp/err.txt" || die "self-test: error does not name $missing"
    done
    mv "$fake_lua/Scripts/main.lua" "$tmp/held"
    rc=0
    (build_zip "$fake_build" "$fake_lua" 9.8.7 "$tmp/dist2") >/dev/null 2>"$tmp/err.txt" || rc=$?
    mv "$tmp/held" "$fake_lua/Scripts/main.lua"
    [ "$rc" -ne 0 ] || die "self-test: packaging succeeded without main.lua"
    grep -q "main.lua" "$tmp/err.txt" || die "self-test: error does not name main.lua"

    # With the menu pak: its four files land in ~mods, and a pak that does not match its hashes is refused.
    fake_pak="$tmp/pak"
    mkdir -p "$fake_pak"
    for ext in pak utoc ucas; do printf '%s' "$ext" >"$fake_pak/$MENU_PAK.$ext"; done
    find_python || die "self-test: needs python3/python"
    "$PYTHON" -c '
import hashlib, json, sys
d, n = sys.argv[1], sys.argv[2]
files = {n + "." + e: hashlib.sha256(e.encode()).hexdigest() for e in ("pak", "utoc", "ucas")}
json.dump({"game_build": "123", "steam_app": 1449110, "rows": ["triggers.enabled"], "files": files}, open(d + "/" + n + ".json", "w"))
' "$fake_pak" "$MENU_PAK"
    zip_path=$(build_zip "$fake_build" "$fake_lua" 9.8.7 "$tmp/dist3" "$fake_pak") || die "self-test: build_zip with the menu pak failed"
    {
        cat "$expected"
        for ext in json pak ucas utoc; do echo "$MENU_PAK_DIR/$MENU_PAK.$ext"; done
    } | LC_ALL=C sort >"$tmp/expected-pak.txt"
    list_zip "$zip_path" >"$tmp/actual-pak.txt"
    if ! diff "$tmp/expected-pak.txt" "$tmp/actual-pak.txt" >"$tmp/diff.txt"; then
        cat "$tmp/diff.txt" >&2
        die "self-test: zip listing with the menu pak differs (< expected, > actual)"
    fi
    printf 'changed' >"$fake_pak/$MENU_PAK.ucas"
    rc=0
    (build_zip "$fake_build" "$fake_lua" 9.8.7 "$tmp/dist4" "$fake_pak") >/dev/null 2>"$tmp/err.txt" || rc=$?
    [ "$rc" -ne 0 ] || die "self-test: packaging accepted a menu pak that does not match its hashes"
    grep -q "$MENU_PAK.ucas" "$tmp/err.txt" || die "self-test: hash error does not name the file"
    rm -f "$fake_pak/$MENU_PAK.json"
    rc=0
    (build_zip "$fake_build" "$fake_lua" 9.8.7 "$tmp/dist5" "$fake_pak") >/dev/null 2>"$tmp/err.txt" || rc=$?
    [ "$rc" -ne 0 ] || die "self-test: packaging accepted a menu pak without its .json"
    grep -q "$MENU_PAK.json" "$tmp/err.txt" || die "self-test: error does not name the .json"

    [ "$(read_version "$ROOT/CMakeLists.txt")" != "" ] || die "self-test: no version in CMakeLists.txt"

    echo "self-test passed"
    trap - EXIT
    rm -rf "$tmp"
}

case "${1:-}" in
--self-test)
    self_test
    ;;
-h | --help)
    sed -n '2,14p' "$0"
    ;;
*)
    build="$ROOT/build/win"
    menu_pak=
    while [ $# -gt 0 ]; do
        case "$1" in
        --menu-pak)
            [ $# -ge 2 ] || die "--menu-pak needs a directory"
            menu_pak=$2
            shift 2
            ;;
        *)
            build=$1
            shift
            ;;
        esac
    done
    version=$(read_version "$ROOT/CMakeLists.txt")
    zip_path=$(build_zip "$build" "$ROOT/lua/$MOD_NAME" "$version" "$ROOT/dist" "$menu_pak")
    echo "Wrote $zip_path"
    echo "Contents:"
    list_zip "$zip_path" | sed 's/^/  /'
    ;;
esac
