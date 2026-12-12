// Reads two data assets from an installed copy of The Outer Worlds 2 and writes them as JSON,
// so the mod can ship defaults without asking the running game to load them.
// The output is the player's own copy of game data: keep it local, never commit it.
using CUE4Parse.FileProvider;
using CUE4Parse.MappingsProvider.Usmap;
using CUE4Parse.UE4.Versions;
using Newtonsoft.Json;

if (args.Length != 3)
{
    Console.Error.WriteLine("usage: ExtractData <game root> <mappings.usmap> <output folder>");
    return 2;
}

var gameRoot = args[0];
var usmap = args[1];
var outDir = args[2];
var paks = Path.Combine(gameRoot, "Arkansas", "Content", "Paks");

if (!Directory.Exists(paks)) { Console.Error.WriteLine($"no Paks folder at {paks}"); return 2; }
if (!File.Exists(usmap)) { Console.Error.WriteLine($"no usmap at {usmap}"); return 2; }
Directory.CreateDirectory(outDir);

// Unversioned properties cannot be read without the usmap, which carries the class layouts.
// The game's archives are not encrypted, so no AES key is submitted; an encrypted build would mount nothing.
var provider = new DefaultFileProvider(paks, SearchOption.TopDirectoryOnly, new VersionContainer(EGame.GAME_UE5_4));
provider.MappingsContainer = new FileUsmapTypeMappingsProvider(usmap);
provider.Initialize();
provider.Mount();
Console.WriteLine($"mounted {provider.MountedVfs.Count} containers, {provider.Files.Count} files");

var assets = new[]
{
    ("AdaptiveTriggerProfiles.uasset", "AdaptiveTriggerProfiles.json"),
    ("ArkansasLightBar_DA.uasset", "ArkansasLightBar_DA.json"),
};

var failed = false;
foreach (var (assetFile, outName) in assets)
{
    // Match by file name rather than a hard-coded mount path: plugin content mounts under varying prefixes.
    var matches = provider.Files.Keys
        .Where(k => k.EndsWith("/" + assetFile, StringComparison.OrdinalIgnoreCase))
        .ToList();
    if (matches.Count != 1)
    {
        Console.Error.WriteLine($"{assetFile}: expected one match, found {matches.Count}: {string.Join(", ", matches)}");
        failed = true;
        continue;
    }

    var path = matches[0];
    Console.WriteLine($"{assetFile}: {path}");
    try
    {
        var exports = provider.LoadPackage(path).GetExports();
        var json = JsonConvert.SerializeObject(exports, Formatting.Indented);
        File.WriteAllText(Path.Combine(outDir, outName), json);
        Console.WriteLine($"wrote {outName} ({json.Length} chars)");
    }
    catch (Exception e)
    {
        // Keep going so one bad asset does not hide the result of the other.
        Console.Error.WriteLine($"{assetFile}: {e.Message}");
        failed = true;
    }
}

return failed ? 1 : 0;
