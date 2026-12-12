# extract-data

Dumps data assets from an installed copy of The Outer Worlds 2 to JSON, so the mod can carry their values instead of asking the running game to load them. With no asset arguments it writes the two the mod ships:

- `AdaptiveTriggerProfiles.json` (`UAdaptiveTriggerDataAsset`: the per-weapon-mode adaptive trigger profiles)
- `ArkansasLightBar_DA.json` (`UArkansasLightBarData`: light bar colours per damage type and state)

It uses [CUE4Parse](https://github.com/FabianFG/CUE4Parse) (Apache-2.0, NuGet package `CUE4Parse` 1.2.2.202612, which targets .NET 10) to read the IoStore archives offline. It never writes to the game folder.

## Run

Needs the .NET 10 SDK (older CUE4Parse builds cannot read usmap v4 files), the game installed, and a `.usmap` mappings file for this exact game build (the assets use unversioned properties; UE4SS can generate one from the running game).

```
dotnet run -c Release --project tools/extract-data -- <game root> <mappings.usmap> <output folder> [asset ...]
```

Each `asset` is a file name (`Weapon_Base.uasset`), a path suffix, or a pattern with `*` that matches anywhere in the mounted path (`*/Player/ForceFeedback/*`, `*/WEAP/*/Weapon_*`). A name without `*` must match exactly one asset, or the run reports it and exits 1; a pattern writes every `.uasset` it matches (and fails only if it matches none). With no `asset`, the two assets above are written under their own names. Otherwise one JSON is written per asset, named by its mounted path with `/` turned into `_` (so same-named assets in different folders do not collide). Matching reads the file list only, so a pattern that matches nothing is cheap to try; a broad one (`*`) writes tens of thousands of files, so keep patterns specific.

Example, the survey behind `docs/coverage.md`:

```
dotnet run -c Release --project tools/extract-data -- "<game root>" "<mappings.usmap>" out/survey "*/Player/ForceFeedback/*" "*/WEAP/*/Weapon_*" "*/WEAP/WeaponModes/*" "*/Item/Gadgets/*"
```

For example, with the game root `C:\Program Files (x86)\Steam\steamapps\common\TheOuterWorlds2`. The tool reads `<game root>\Arkansas\Content\Paks`. The archives are read-only here; reading them while the game runs worked on the dev PC.

## Notes

- The output is the player's own copy of game data, for local use. Do not commit it or redistribute it. `tools/extract-data/out/` and `*.json` here are git-ignored, and so are the two output file names anywhere in the repo, so use an output folder outside the repo or `tools/extract-data/out/`.
- The two assets read fine without the Oodle library. If a future game build compresses them with Oodle, CUE4Parse needs `OodleHelper.Initialize(<path to oodle-data-shared.dll>)`, which downloads the library from github.com/WorkingRobot/OodleUE; add that call to `Program.cs` then.
- A PC without the .NET 10 SDK can run a self-contained build: `dotnet publish -c Release -r win-x64 --self-contained -p:PublishSingleFile=true` on any machine with the SDK, then copy `ExtractData.exe`.
- The custom-trigger table is keyed by `FLocString` (`StringTableID`, `StringID`, `StringTableName`), not by text. Properties that equal the class default are absent from the output.
- The tool is not part of `scripts/gate.sh` or the CMake build; it needs .NET, which the Gate does not have.
