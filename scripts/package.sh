#!/bin/sh
# Builds dist/OW2DualSense-<version>.zip from a finished Windows build.
#
#   scripts/package.sh [build dir]     default: build/win
#   scripts/package.sh --self-test     check the zip layout against a fake tree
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

read_version() { # read_version <CMakeLists.txt>
    need_file "$1" "the project version is read from it"
    v=$(sed -n 's/^project([^)]*VERSION[[:space:]]*\([0-9][0-9.]*\).*/\1/p' "$1" | head -n 1)
    [ -n "$v" ] || die "no project(... VERSION x.y.z ...) line in $1"
    echo "$v"
}

# build_zip <build dir> <lua mod dir> <version> <output dir>
build_zip() {
    build=$1
    lua_mod=$2
    version=$3
    outdir=$4

    need_file "$build/xinput1_4.dll" "build the Windows DLL first"
    need_file "$build/ow2ds_tool.exe" "build the Windows tool first"
    [ -d "$lua_mod" ] || die "missing input: $lua_mod (the UE4SS Lua mod folder)"
    need_file "$lua_mod/enabled.txt" "UE4SS only loads a mod folder that has it"
    need_file "$lua_mod/Scripts/main.lua" "the Lua mod entry point"

    stage=$(mktemp -d "${TMPDIR:-/tmp}/ow2ds-package.XXXXXX")
    trap 'rm -rf "$stage"' EXIT

    mkdir -p "$stage/$GAME_BIN_DIR" "$stage/$UE4SS_MODS_DIR"
    cp "$build/xinput1_4.dll" "$build/ow2ds_tool.exe" "$stage/$GAME_BIN_DIR/"
    cp -R "$lua_mod" "$stage/$UE4SS_MODS_DIR/$MOD_NAME"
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
    sed -n '2,8p' "$0"
    ;;
*)
    build=${1:-"$ROOT/build/win"}
    version=$(read_version "$ROOT/CMakeLists.txt")
    zip_path=$(build_zip "$build" "$ROOT/lua/$MOD_NAME" "$version" "$ROOT/dist")
    echo "Wrote $zip_path"
    echo "Contents:"
    list_zip "$zip_path" | sed 's/^/  /'
    ;;
esac
