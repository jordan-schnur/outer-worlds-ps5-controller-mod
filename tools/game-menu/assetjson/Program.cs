// assetjson to-json <in.uasset> <mappings.usmap> <out.json>
// assetjson to-asset <in.json> <mappings.usmap> <out.uasset>   (writes the .uexp beside it)
// The menu mod's edits are made on the JSON by tools/game-menu/build_menu_pak.py.
using System;
using System.IO;
using UAssetAPI;
using UAssetAPI.UnrealTypes;
using UAssetAPI.Unversioned;

static int Fail(string m) { Console.Error.WriteLine("assetjson: " + m); return 1; }

if (args.Length != 4) return Fail("usage: assetjson to-json <in.uasset> <usmap> <out.json> | to-asset <in.json> <usmap> <out.uasset>");
var (mode, input, usmapPath, output) = (args[0], args[1], args[2], args[3]);
if (!File.Exists(input)) return Fail("no such file: " + input);
if (!File.Exists(usmapPath)) return Fail("no such file: " + usmapPath);
var usmap = new Usmap(usmapPath);
try
{
    if (mode == "to-json")
    {
        var asset = new UAsset(input, EngineVersion.VER_UE5_4, usmap);
        File.WriteAllText(output, asset.SerializeJson(true));
        return 0;
    }
    if (mode == "to-asset")
    {
        var asset = UAsset.DeserializeJson(File.ReadAllText(input));
        asset.Mappings = usmap;
        Directory.CreateDirectory(Path.GetDirectoryName(Path.GetFullPath(output)));
        asset.Write(output);
        return 0;
    }
    return Fail("unknown mode " + mode);
}
catch (Exception e)
{
    return Fail(e.GetType().Name + ": " + e.Message);
}
