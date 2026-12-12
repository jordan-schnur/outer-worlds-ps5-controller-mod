package.path = (arg[0]:match("^(.*)[/\\]") or ".") .. "/?.lua;" .. package.path
local H = require("helper")
local pl = require("ow2ds.probe_logic")

-- name matching is case-insensitive and plain-text
H.eq(pl.name_matches("Foo.WeaponComponent", { "weapon" }), true, "case-insensitive")
H.eq(pl.name_matches("Foo.Bar", { "weapon", "ammo" }), false, "no match")
H.eq(pl.name_matches("a.b", { "." }), true, "patterns are plain text")
H.eq(pl.name_matches("axb", { "." }), false, "not a Lua pattern")
H.eq(pl.name_matches(nil, { "x" }), false, "nil name")
H.truthy(pl.name_matches("bIsDead", pl.GAMEPLAY_WORDS), "dead")
H.truthy(pl.name_matches("EquippedWeapon", pl.GAMEPLAY_WORDS), "weapon")
H.truthy(pl.name_matches("CurrentHealth", pl.GAMEPLAY_WORDS), "health")
H.truthy(pl.name_matches("HazardState", pl.GAMEPLAY_WORDS), "hazard")
H.eq(pl.name_matches("Mesh", pl.GAMEPLAY_WORDS), false, "unrelated")
H.truthy(pl.name_matches("/Game/UI/Settings/GamepadIcons.X", pl.INPUT_WORDS), "input words")
H.truthy(pl.name_matches("SonyControllerIcons", pl.ASSET_WORDS), "asset words")
H.eq(pl.name_matches("DifficultyLevel", pl.INPUT_WORDS), false, "difficulty is not input")

-- numbered files never overwrite an earlier run
local existing = {}
local function exists(p) return existing[p] == true end
H.eq(pl.next_path("C:/m/ow2ds_probe.txt", exists), "C:/m/ow2ds_probe.txt", "first file")
existing["C:/m/ow2ds_probe.txt"] = true
H.eq(pl.next_path("C:/m/ow2ds_probe.txt", exists), "C:/m/ow2ds_probe_2.txt", "second file")
existing["C:/m/ow2ds_probe_2.txt"] = true
H.eq(pl.next_path("C:/m/ow2ds_probe.txt", exists), "C:/m/ow2ds_probe_3.txt", "third file")
H.eq(pl.next_path("noext", function() return false end), "noext", "no extension")
existing["noext"] = true
H.eq(pl.next_path("noext", exists), "noext_2", "no extension numbered")

-- budget: bytes and time caps
local t = 0
local b = pl.new_budget{ max_bytes = 20, max_seconds = 5, clock = function() return t end }
H.eq(b:add("0123456789"), true, "first line fits")
H.eq(b:exhausted(), false, "not exhausted")
H.eq(b:add("0123456789"), false, "second line exceeds the byte cap")
H.eq(b:exhausted(), true, "exhausted by bytes")
H.truthy(b:text():find("truncated", 1, true), "text says it was truncated")
b = pl.new_budget{ max_bytes = 1000, max_seconds = 5, clock = function() return t end }
t = 6
H.eq(b:add("x"), false, "time cap")
H.eq(b:exhausted(), true, "exhausted by time")
H.truthy(b:text():find("time", 1, true), "mentions time")

-- auto-run: 20 seconds after the controller stops being the main-menu one, once
local w = pl.new_menu_watch{ delay = 20, menu_word = "MainMenu" }
H.eq(w:observe(0, nil), false, "no controller")
H.eq(w:observe(1, "OwMainMenuPlayerController_BP_C"), false, "in the menu")
H.eq(w:observe(10, "OwMainMenuPlayerController_BP_C"), false, "still in the menu")
H.eq(w:observe(20, "OwPlayerController_BP_C"), false, "left the menu, timer starts")
H.eq(w:observe(39, "OwPlayerController_BP_C"), false, "19 seconds in")
H.eq(w:observe(40, "OwPlayerController_BP_C"), true, "20 seconds in: fire")
H.eq(w:observe(100, "OwPlayerController_BP_C"), false, "only once")
w = pl.new_menu_watch{ delay = 20, menu_word = "MainMenu" }
w:observe(0, "OwPlayerController_BP_C")
H.eq(w:observe(10, "OwMainMenuPlayerController_BP_C"), false, "back to the menu resets")
H.eq(w:observe(15, "OwPlayerController_BP_C"), false, "restart timer")
H.eq(w:observe(36, "OwPlayerController_BP_C"), true, "fires after a fresh 20s")
H.eq(w:observe(37, nil), false, "nil is ignored")
local seen = { ["d/ow2ds_glyphs_1.txt"] = true, ["d/ow2ds_glyphs_2.txt"] = true }
H.eq(pl.numbered_path("d/ow2ds_glyphs", ".txt", function(p) return seen[p] end), "d/ow2ds_glyphs_3.txt", "numbered from 1, first free")
H.eq(pl.numbered_path("d/ow2ds_glyphs", ".txt", function() return false end), "d/ow2ds_glyphs_1.txt", "first")
H.done("probe_logic")
