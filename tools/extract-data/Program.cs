// Reads data assets from an installed copy of The Outer Worlds 2 and writes each as JSON: by default the
// two the mod ships defaults from, or any assets named on the command line (names or * patterns).
// The output is the player's own copy of game data: keep it local, never commit it.
using CUE4Parse.FileProvider;
using CUE4Parse.MappingsProvider.Usmap;
using CUE4Parse.UE4.Versions;
using Newtonsoft.Json;

if (args.Length < 3)
{
    Console.Error.WriteLine("usage: ExtractData <game root> <mappings.usmap> <output folder> [asset ...]");
    Console.Error.WriteLine("  asset: a file name (Foo.uasset), a path suffix, or a pattern with * (Weapon_*.uasset, */ForceFeedback/*).");
    Console.Error.WriteLine("  With no asset, the two trigger and light bar assets are written.");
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

var requested = args.Skip(3).ToList();
var isDefault = requested.Count == 0;
if (isDefault) requested = new() { "AdaptiveTriggerProfiles.uasset", "ArkansasLightBar_DA.uasset" };

// A name without * must match exactly one file (as before); a pattern writes every match.
// The output name is the asset path with / turned into __, so same-named assets in different folders do not collide.
bool Glob(string key, string pat)
{
    var rx = "^.*" + System.Text.RegularExpressions.Regex.Escape(pat).Replace("\\*", ".*") + "$";
    return System.Text.RegularExpressions.Regex.IsMatch(key, rx, System.Text.RegularExpressions.RegexOptions.IgnoreCase);
}

var failed = false;
var written = 0;
foreach (var req in requested)
{
    var isPattern = req.Contains('*');
    var matches = provider.Files.Keys
        .Where(k => isPattern ? Glob(k, req) : k.EndsWith("/" + req, StringComparison.OrdinalIgnoreCase) || k.Equals(req, StringComparison.OrdinalIgnoreCase))
        .Where(k => k.EndsWith(".uasset", StringComparison.OrdinalIgnoreCase))
        .OrderBy(k => k, StringComparer.Ordinal)
        .ToList();
    if (matches.Count == 0 || (!isPattern && matches.Count != 1))
    {
        Console.Error.WriteLine($"{req}: expected {(isPattern ? "at least one" : "one")} match, found {matches.Count}: {string.Join(", ", matches.Take(5))}");
        failed = true;
        continue;
    }

    foreach (var path in matches)
    {
        // The default pair keeps the short names the mod's build expects.
        var outName = (isDefault ? Path.GetFileNameWithoutExtension(path) : path.Replace('/', '_').Replace(".uasset", "")) + ".json";
        try
        {
            var exports = provider.LoadPackage(path).GetExports();
            var json = JsonConvert.SerializeObject(exports, Formatting.Indented);
            File.WriteAllText(Path.Combine(outDir, outName), json);
            written++;
            Console.WriteLine($"wrote {outName} ({json.Length} chars) <- {path}");
        }
        catch (Exception e)
        {
            // Keep going so one bad asset does not hide the rest.
            Console.Error.WriteLine($"{path}: {e.Message}");
            failed = true;
        }
    }
}
Console.WriteLine($"{written} written");
return failed ? 1 : 0;
