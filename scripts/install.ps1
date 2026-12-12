<#
.SYNOPSIS
Installs or removes OW2 DualSense in a Steam copy of The Outer Worlds 2.

.DESCRIPTION
Finds the game through Steam, copies the mod in, and sets up UE4SS with the
settings this game needs when UE4SS is not there yet. Run it from the unzipped
release folder (install.cmd does that with a double-click).

.PARAMETER GameDir
The game's root folder (the one holding the Arkansas folder). Found through
Steam when omitted.

.PARAMETER Zip
A release zip to install from. Defaults to the files beside this script, then
to an OW2DualSense-*.zip beside it.

.PARAMETER NoUE4SS
Install only the DLL (input and rumble). Skips UE4SS and the Lua mod, so no
adaptive triggers, light bar states or PlayStation prompts.

.PARAMETER NoMenuPak
Do not install the menu pak (the DualSense rows in the game's Options menu), and
remove it if an earlier install put it there. -NoUE4SS implies this: without the
Lua mod nothing reads the rows.

.PARAMETER UE4SSTag
The RE-UE4SS release to download when UE4SS is missing. Defaults to
experimental-latest; pass v4.0.0 for the last stable release.

.PARAMETER Probe
Turn on the Lua mod's probe, which writes ow2ds_probe.txt on the next run of
the game.

.PARAMETER Uninstall
Remove the mod. UE4SS stays unless -RemoveUE4SS is also given and this script
installed it.

.PARAMETER DryRun
Show what would happen and change nothing.

.PARAMETER SkipCheck
Do not run ow2ds_tool at the end to look for a controller.

.PARAMETER Force
Carry on while the game is running. Windows will refuse to replace a loaded DLL.
#>
[CmdletBinding()]
param(
    [string]$GameDir,
    [string]$Zip,
    [switch]$NoUE4SS,
    [switch]$NoMenuPak,
    # The rolling build, because its settings for this game (with the signatures
    # the game needs) are newer than the last stable release carries.
    [string]$UE4SSTag = 'experimental-latest',
    [switch]$Probe,
    [switch]$Uninstall,
    [switch]$RemoveUE4SS,
    [switch]$DryRun,
    [switch]$SkipCheck,
    [switch]$Force
)

Set-StrictMode -Version 2
$ErrorActionPreference = 'Stop'
# Windows PowerShell 5.1 defaults to TLS 1.0, which GitHub refuses.
[Net.ServicePointManager]::SecurityProtocol = [Net.ServicePointManager]::SecurityProtocol -bor [Net.SecurityProtocolType]::Tls12
# The progress bar makes Invoke-WebRequest many times slower in 5.1.
$ProgressPreference = 'SilentlyContinue'

$GameFolderName = 'TheOuterWorlds2'
$BinRel = 'Arkansas\Binaries\Win64'
$GameExe = 'TheOuterWorlds2-Win64-Shipping.exe'
$ModName = 'OW2DualSense'
$UE4SSRepo = 'UE4SS-RE/RE-UE4SS'
$UE4SSConfigFolder = 'The Outer Worlds 2'
# Written into the game's Win64 folder so uninstall knows what this script added.
$MarkerName = 'ow2ds-install.json'
$SteamAppId = '1449110'
# The menu pak (AGENTS.md, "Game files"): edited copies of two of the game's menu assets plus our rows,
# built for one game build. The .json beside it records that build and the files' hashes.
$MenuPakRel = 'Arkansas\Content\Paks\~mods'
$MenuPakName = 'z_OW2DualSense_P'
$MenuPakFiles = @("$MenuPakName.pak", "$MenuPakName.utoc", "$MenuPakName.ucas", "$MenuPakName.json")

function Say([string]$Text) { Write-Host $Text }
function Step([string]$Text) { Write-Host "==> $Text" -ForegroundColor Cyan }
function Warn([string]$Text) { Write-Host "warning: $Text" -ForegroundColor Yellow }

function Invoke-Change([string]$What, [scriptblock]$Action) {
    if ($DryRun) { Say "  would: $What"; return }
    Say "  $What"
    & $Action
}

function Get-SteamLibraries {
    $roots = @()
    foreach ($key in 'HKCU:\Software\Valve\Steam', 'HKLM:\SOFTWARE\WOW6432Node\Valve\Steam', 'HKLM:\SOFTWARE\Valve\Steam') {
        $props = Get-ItemProperty -Path $key -ErrorAction SilentlyContinue
        if ($null -eq $props) { continue }
        foreach ($name in 'SteamPath', 'InstallPath') {
            $member = $props.PSObject.Properties[$name]
            if ($null -ne $member -and $member.Value) { $roots += ($member.Value -replace '/', '\') }
        }
    }
    $libs = @()
    foreach ($root in ($roots | Select-Object -Unique)) {
        $libs += $root
        $vdf = Join-Path $root 'steamapps\libraryfolders.vdf'
        if (Test-Path -LiteralPath $vdf) {
            foreach ($line in Get-Content -LiteralPath $vdf) {
                if ($line -match '^\s*"path"\s+"(.+)"\s*$') { $libs += ($Matches[1] -replace '\\\\', '\') }
            }
        }
    }
    return @($libs | Select-Object -Unique)
}

function Find-GameDir {
    foreach ($lib in Get-SteamLibraries) {
        $candidate = Join-Path $lib "steamapps\common\$GameFolderName"
        if (Test-Path -LiteralPath (Join-Path $candidate "$BinRel\$GameExe")) { return $candidate }
    }
    return $null
}

function Get-Payload {
    # Returns the folder that holds Arkansas\Binaries\Win64\xinput1_4.dll.
    $here = Split-Path -Parent $PSCommandPath
    if (-not $Zip) {
        if (Test-Path -LiteralPath (Join-Path $here "$BinRel\xinput1_4.dll")) { return $here }
        $found = @(Get-ChildItem -LiteralPath $here -Filter "$ModName-*.zip" -ErrorAction SilentlyContinue | Sort-Object LastWriteTime -Descending)
        if ($found.Count -gt 0) { $script:Zip = $found[0].FullName }
    }
    if (-not $Zip) {
        throw "No mod files found. Run this from the unzipped release folder, or pass -Zip <path to $ModName-x.y.z.zip>."
    }
    if (-not (Test-Path -LiteralPath $Zip)) { throw "Zip not found: $Zip" }
    $dest = Join-Path $script:Scratch 'payload'
    Expand-Archive -LiteralPath $Zip -DestinationPath $dest -Force
    if (-not (Test-Path -LiteralPath (Join-Path $dest "$BinRel\xinput1_4.dll"))) {
        throw "$Zip does not look like an $ModName release (no $BinRel\xinput1_4.dll inside)."
    }
    return $dest
}

function Get-FileHashOrNull([string]$Path) {
    if (Test-Path -LiteralPath $Path) { return (Get-FileHash -LiteralPath $Path -Algorithm SHA256).Hash }
    return $null
}

function Read-Marker([string]$Bin) {
    $path = Join-Path $Bin $MarkerName
    if (-not (Test-Path -LiteralPath $path)) { return $null }
    try { return (Get-Content -LiteralPath $path -Raw | ConvertFrom-Json) } catch { return $null }
}

function Get-MarkerValue($Marker, [string]$Name) {
    if ($null -eq $Marker) { return $null }
    $member = $Marker.PSObject.Properties[$Name]
    if ($null -eq $member) { return $null }
    return $member.Value
}

function Get-UE4SSLayout([string]$Bin) {
    # Current releases keep everything in Win64\ue4ss; older ones sat directly in Win64.
    if (Test-Path -LiteralPath (Join-Path $Bin 'ue4ss\UE4SS.dll')) {
        return @{ Installed = $true; Root = (Join-Path $Bin 'ue4ss') }
    }
    if (Test-Path -LiteralPath (Join-Path $Bin 'UE4SS.dll')) {
        return @{ Installed = $true; Root = $Bin }
    }
    return @{ Installed = $false; Root = (Join-Path $Bin 'ue4ss') }
}

function Get-ReleaseAsset([string]$Tag, [string]$Pattern) {
    $release = Invoke-RestMethod -Uri "https://api.github.com/repos/$UE4SSRepo/releases/tags/$Tag" -Headers @{ 'User-Agent' = 'ow2ds-install' }
    $asset = @($release.assets | Where-Object { $_.name -match $Pattern } | Sort-Object created_at -Descending)
    if ($asset.Count -eq 0) { return $null }
    return $asset[0]
}

function Install-UE4SS([string]$Bin) {
    Step "Installing UE4SS $UE4SSTag"
    if ($DryRun) { Say "  would: download UE4SS $UE4SSTag from github.com/$UE4SSRepo and unzip it into $Bin"; return }
    $asset = Get-ReleaseAsset $UE4SSTag '^UE4SS_v[0-9][^/]*\.zip$'
    if ($null -eq $asset) { throw "No UE4SS zip in release $UE4SSTag of $UE4SSRepo." }
    $zipPath = Join-Path $script:Scratch $asset.name
    Say "  downloading $($asset.name)"
    Invoke-WebRequest -Uri $asset.browser_download_url -OutFile $zipPath -UseBasicParsing
    $unpacked = Join-Path $script:Scratch 'ue4ss'
    Expand-Archive -LiteralPath $zipPath -DestinationPath $unpacked -Force
    if (-not (Test-Path -LiteralPath (Join-Path $unpacked 'dwmapi.dll'))) {
        throw "$($asset.name) has no dwmapi.dll at its root; the UE4SS layout changed and this script needs updating."
    }
    Say "  copying UE4SS into $Bin"
    Copy-Item -Path (Join-Path $unpacked '*') -Destination $Bin -Recurse -Force
}

function Install-UE4SSGameConfig([string]$UE4SSRoot) {
    Step 'Applying the UE4SS settings for this game'
    if ($DryRun) { Say "  would: copy the '$UE4SSConfigFolder' custom game config into $UE4SSRoot"; return }
    $source = $null
    # The stable release may predate this game's config, so fall back to the rolling one.
    foreach ($tag in @($UE4SSTag, 'experimental-latest') | Select-Object -Unique) {
        try {
            $asset = Get-ReleaseAsset $tag '^zCustomGameConfigs\.zip$'
            if ($null -eq $asset) { continue }
            $zipPath = Join-Path $script:Scratch "configs-$tag.zip"
            Invoke-WebRequest -Uri $asset.browser_download_url -OutFile $zipPath -UseBasicParsing
            $unpacked = Join-Path $script:Scratch "configs-$tag"
            Expand-Archive -LiteralPath $zipPath -DestinationPath $unpacked -Force
            $match = @(Get-ChildItem -LiteralPath $unpacked -Recurse -Directory | Where-Object { $_.Name -eq $UE4SSConfigFolder })
            if ($match.Count -gt 0) { $source = $match[0].FullName; Say "  using the config from release $tag"; break }
        } catch {
            Warn "could not read the custom game configs of release ${tag}: $($_.Exception.Message)"
        }
    }
    if ($null -eq $source) {
        Warn "no '$UE4SSConfigFolder' config found in the UE4SS releases. UE4SS may not start with this game; see docs/install.md."
        return $false
    }
    $settings = Join-Path $UE4SSRoot 'UE4SS-settings.ini'
    if ((Test-Path -LiteralPath $settings) -and -not (Test-Path -LiteralPath "$settings.ow2ds-backup")) {
        Copy-Item -LiteralPath $settings -Destination "$settings.ow2ds-backup"
    }
    Copy-Item -Path (Join-Path $source '*') -Destination $UE4SSRoot -Recurse -Force
    return $true
}

function Set-ProbeFlag([string]$ConfigPath) {
    if (-not (Test-Path -LiteralPath $ConfigPath)) { return }
    $text = Get-Content -LiteralPath $ConfigPath -Raw
    $new = [regex]::Replace($text, '(?m)^(\s*probe\s*=\s*)false', '${1}true')
    if ($new -ne $text) { Set-Content -LiteralPath $ConfigPath -Value $new -NoNewline -Encoding ASCII }
}

function Get-GameBuild([string]$Game) {
    # Steam writes the installed build into steamapps\appmanifest_<app id>.acf, two folders above the
    # game (steamapps\common\TheOuterWorlds2). Returns $null for a copy Steam does not manage.
    $common = Split-Path -Parent $Game
    $steamapps = Split-Path -Parent $common
    if (-not $steamapps) { return $null }
    $acf = Join-Path $steamapps "appmanifest_$SteamAppId.acf"
    if (-not (Test-Path -LiteralPath $acf)) { return $null }
    foreach ($line in Get-Content -LiteralPath $acf) {
        if ($line -match '^\s*"buildid"\s+"(\d+)"\s*$') { return $Matches[1] }
    }
    return $null
}

function Remove-MenuPak([string]$Game) {
    $dir = Join-Path $Game $MenuPakRel
    foreach ($name in $MenuPakFiles) {
        $path = Join-Path $dir $name
        if (Test-Path -LiteralPath $path) { Invoke-Change "delete $MenuPakRel\$name" { Remove-Item -LiteralPath $path -Force } }
    }
    # Other mods share ~mods, so it goes only when nothing else is left in it.
    if ((Test-Path -LiteralPath $dir) -and @(Get-ChildItem -LiteralPath $dir -Force).Count -eq 0) {
        Invoke-Change "delete the empty $MenuPakRel folder" { Remove-Item -LiteralPath $dir -Force }
    }
}

function Get-MenuPakStamp([string]$Payload) {
    # Checks the release's menu pak before anything is changed, so a damaged release stops the install
    # with the game untouched. Returns the pak's .json, or $null when the release has no pak.
    $source = Join-Path $Payload $MenuPakRel
    if (-not (Test-Path -LiteralPath (Join-Path $source "$MenuPakName.utoc"))) { return $null }
    foreach ($name in $MenuPakFiles) {
        if (-not (Test-Path -LiteralPath (Join-Path $source $name))) { throw "The release's menu pak is incomplete: $name is missing." }
    }
    $stamp = Get-Content -LiteralPath (Join-Path $source "$MenuPakName.json") -Raw | ConvertFrom-Json
    foreach ($name in $MenuPakFiles | Where-Object { $_ -notlike '*.json' }) {
        $recorded = $stamp.files.PSObject.Properties[$name]
        $have = Get-FileHashOrNull (Join-Path $source $name)
        if ($null -eq $recorded -or [string]$recorded.Value -ne $have.ToLowerInvariant()) { throw "The release's menu pak is damaged: $name does not match its recorded hash." }
    }
    return $stamp
}

function Install-MenuPak([string]$Game, [string]$Payload, $Stamp) {
    # Returns the game build the pak was made for, or $null when no pak was installed.
    if ($NoUE4SS -or $NoMenuPak) {
        Step 'Skipping the menu pak'
        Remove-MenuPak $Game
        return $null
    }
    if ($null -eq $Stamp) {
        Step 'This release has no menu pak; the DualSense rows stay out of the game menu'
        return $null
    }
    Step "Installing the menu pak into $MenuPakRel"
    $source = Join-Path $Payload $MenuPakRel
    $dest = Join-Path $Game $MenuPakRel
    Invoke-Change "copy the four $MenuPakName files" {
        New-Item -ItemType Directory -Path $dest -Force | Out-Null
        foreach ($name in $MenuPakFiles) { Copy-Item -LiteralPath (Join-Path $source $name) -Destination (Join-Path $dest $name) -Force }
    }
    # The pak holds copies of two of the game's own menu assets, so after a game update it may hide the
    # update's menu changes or fail to load. Warn and carry on: the player decides.
    $built = [string]$Stamp.game_build
    $installed = Get-GameBuild $Game
    if ($null -eq $installed) {
        Warn "Could not read the game's Steam build (no appmanifest_$SteamAppId.acf), so the menu pak, made for build $built, is not checked against it."
    } elseif ($installed -ne $built) {
        Warn "The menu pak was made for game build $built, and this game is build $installed. If the game misbehaves in Options, run uninstall or install with -NoMenuPak, and look for a newer release."
    } else {
        Say "  made for this game build ($installed)"
    }
    return $built
}

function Install-Mod([string]$Game) {
    $bin = Join-Path $Game $BinRel
    $payload = Get-Payload
    $payloadBin = Join-Path $payload $BinRel
    # A pak the player skips is not checked, so a damaged one cannot block -NoMenuPak.
    $menuPakStamp = $null
    if (-not ($NoUE4SS -or $NoMenuPak)) { $menuPakStamp = Get-MenuPakStamp $payload }
    $marker = Read-Marker $bin
    $installedUE4SS = [bool](Get-MarkerValue $marker 'installedUE4SS')

    Step "Installing the DLL into $bin"
    $dll = Join-Path $bin 'xinput1_4.dll'
    $newHash = Get-FileHashOrNull (Join-Path $payloadBin 'xinput1_4.dll')
    $oldHash = Get-FileHashOrNull $dll
    $ours = Get-MarkerValue $marker 'dllSha256'
    # A xinput1_4.dll we did not put there belongs to another mod; keep it so uninstall can put it back.
    if ($null -ne $oldHash -and $oldHash -ne $newHash -and $oldHash -ne $ours -and -not (Test-Path -LiteralPath "$dll.ow2ds-backup")) {
        Invoke-Change 'keep the existing xinput1_4.dll as xinput1_4.dll.ow2ds-backup' { Move-Item -LiteralPath $dll -Destination "$dll.ow2ds-backup" }
    }
    Invoke-Change 'copy xinput1_4.dll' { Copy-Item -LiteralPath (Join-Path $payloadBin 'xinput1_4.dll') -Destination $dll -Force }
    Invoke-Change 'copy ow2ds_tool.exe' { Copy-Item -LiteralPath (Join-Path $payloadBin 'ow2ds_tool.exe') -Destination (Join-Path $bin 'ow2ds_tool.exe') -Force }

    $configApplied = $false
    $ue4ssFresh = $false
    if (-not $NoUE4SS) {
        $layout = Get-UE4SSLayout $bin
        if ($layout.Installed) {
            Step "UE4SS is already installed in $($layout.Root); leaving it as it is"
        } else {
            Install-UE4SS $bin
            $installedUE4SS = $true
            $ue4ssFresh = $true
            $layout = Get-UE4SSLayout $bin
            if (-not $DryRun -and -not $layout.Installed) { throw 'UE4SS was unpacked but UE4SS.dll is not where expected.' }
            $configApplied = [bool](Install-UE4SSGameConfig $layout.Root)
        }

        Step 'Installing the Lua mod'
        $mods = Join-Path $layout.Root 'Mods'
        $modDest = Join-Path $mods $ModName
        $modSource = @(Get-ChildItem -LiteralPath $payload -Recurse -Directory | Where-Object { $_.Name -eq $ModName -and (Test-Path -LiteralPath (Join-Path $_.FullName 'Scripts\main.lua')) })
        if ($modSource.Count -eq 0) { throw "The release has no $ModName Lua mod inside." }
        $userConfig = Join-Path $modDest 'Scripts\config.lua'
        $savedConfig = $null
        if (Test-Path -LiteralPath $userConfig) { $savedConfig = Get-Content -LiteralPath $userConfig -Raw }
        Invoke-Change "copy the mod to $modDest" {
            if (Test-Path -LiteralPath $modDest) { Remove-Item -LiteralPath $modDest -Recurse -Force }
            New-Item -ItemType Directory -Path $mods -Force | Out-Null
            Copy-Item -LiteralPath $modSource[0].FullName -Destination $modDest -Recurse -Force
            # An edited config survives an upgrade; the shipped one is kept beside it for comparison.
            if ($null -ne $savedConfig) {
                Copy-Item -LiteralPath $userConfig -Destination "$userConfig.new" -Force
                Set-Content -LiteralPath $userConfig -Value $savedConfig -NoNewline -Encoding ASCII
            }
        }
        if ($Probe) { Invoke-Change 'turn on the probe in config.lua' { Set-ProbeFlag $userConfig } }
    }

    $menuPakBuild = Install-MenuPak $Game $payload $menuPakStamp

    if (-not $DryRun) {
        $record = [ordered]@{
            version        = (Get-Item -LiteralPath $dll).VersionInfo.FileVersion
            dllSha256      = $newHash
            installedUE4SS = $installedUE4SS
            ue4ssTag       = $(if ($installedUE4SS) { $UE4SSTag } else { $null })
            installedAt    = (Get-Date).ToString('s')
            menuPak        = ($null -ne $menuPakBuild)
            menuPakBuild   = $menuPakBuild
        }
        $record | ConvertTo-Json | Set-Content -LiteralPath (Join-Path $bin $MarkerName) -Encoding ASCII
    }

    if (-not $SkipCheck) {
        Step 'Checking for a controller'
        if ($DryRun) {
            Say '  would: run ow2ds_tool.exe list'
        } else {
            try { & (Join-Path $bin 'ow2ds_tool.exe') list 2>&1 | ForEach-Object { Say "  $_" } } catch { Warn "ow2ds_tool could not run: $($_.Exception.Message)" }
        }
    }

    Say ''
    Say $(if ($DryRun) { 'Dry run finished; nothing was changed.' } else { 'Installed.' })
    Say 'Before you play:'
    Say '  1. Steam > The Outer Worlds 2 > Properties > Controller > Disable Steam Input.'
    Say '  2. Close DSX; it would hold the controller.'
    if ($ue4ssFresh -and -not $configApplied -and -not $DryRun) {
        Warn 'UE4SS was installed without the settings for this game.'
    }
    Say "Logs: $bin\ow2ds.log, and UE4SS.log in the ue4ss folder."
}

function Uninstall-Mod([string]$Game) {
    $bin = Join-Path $Game $BinRel
    $marker = Read-Marker $bin
    Step "Removing the mod from $bin"
    $dll = Join-Path $bin 'xinput1_4.dll'
    foreach ($name in 'xinput1_4.dll', 'ow2ds_tool.exe', 'ow2ds.ini', 'ow2ds.log', $MarkerName) {
        $path = Join-Path $bin $name
        if (Test-Path -LiteralPath $path) { Invoke-Change "delete $name" { Remove-Item -LiteralPath $path -Force } }
    }
    if (Test-Path -LiteralPath "$dll.ow2ds-backup") {
        Invoke-Change 'put back the xinput1_4.dll that was there before' { Move-Item -LiteralPath "$dll.ow2ds-backup" -Destination $dll }
    }
    $layout = Get-UE4SSLayout $bin
    $modDest = Join-Path (Join-Path $layout.Root 'Mods') $ModName
    if (Test-Path -LiteralPath $modDest) { Invoke-Change "delete $modDest" { Remove-Item -LiteralPath $modDest -Recurse -Force } }
    Remove-MenuPak $Game

    if ($RemoveUE4SS) {
        if (-not [bool](Get-MarkerValue $marker 'installedUE4SS')) {
            Warn 'UE4SS was not installed by this script, so it is left alone.'
        } elseif ($layout.Installed -and $layout.Root -ne $bin) {
            Invoke-Change 'delete the ue4ss folder and its dwmapi.dll loader' {
                Remove-Item -LiteralPath $layout.Root -Recurse -Force
                $loader = Join-Path $bin 'dwmapi.dll'
                if (Test-Path -LiteralPath $loader) { Remove-Item -LiteralPath $loader -Force }
            }
        }
    }
    Say $(if ($DryRun) { 'Dry run finished; nothing was changed.' } else { 'Removed.' })
}

$script:Scratch = Join-Path ([IO.Path]::GetTempPath()) ("ow2ds-install-" + [Guid]::NewGuid().ToString('N'))
New-Item -ItemType Directory -Path $script:Scratch -Force | Out-Null
try {
    if (-not $GameDir) {
        $GameDir = Find-GameDir
        if (-not $GameDir) { throw 'Could not find The Outer Worlds 2 in any Steam library. Pass -GameDir "<path to TheOuterWorlds2>".' }
    }
    if (-not (Test-Path -LiteralPath (Join-Path $GameDir "$BinRel\$GameExe"))) {
        throw "$GameDir does not hold $BinRel\$GameExe."
    }
    Say "Game: $GameDir"

    $running = @(Get-Process -ErrorAction SilentlyContinue | Where-Object { $_.ProcessName -like 'TheOuterWorlds2*' })
    if ($running.Count -gt 0) {
        if ($DryRun -or $Force) { Warn 'The game is running.' }
        else { throw 'The game is running. Close it and run this again.' }
    }
    if (@(Get-Process -Name 'DSX' -ErrorAction SilentlyContinue).Count -gt 0) {
        Warn 'DSX is running. Close it before playing, or it and the mod will both drive the controller.'
    }

    if ($Uninstall) { Uninstall-Mod $GameDir } else { Install-Mod $GameDir }
} catch {
    # A player needs the sentence, not a PowerShell stack trace.
    Write-Host "error: $($_.Exception.Message)" -ForegroundColor Red
    exit 1
} finally {
    Remove-Item -LiteralPath $script:Scratch -Recurse -Force -ErrorAction SilentlyContinue
}
