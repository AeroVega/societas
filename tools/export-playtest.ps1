# Builds a standalone playtest folder at build/playtest: Societas.exe (the
# Godot runtime), Societas.pck (the game) and the simulation DLL. Double-click
# Societas.exe to play; Societas.console.exe shows the log.
# No export templates are needed: the Godot binary loads the .pck that shares
# its name.
#   tools/export-playtest.ps1            build if sources changed, then export
#   tools/export-playtest.ps1 -NoBuild   export the existing build
#   tools/export-playtest.ps1 -NewGameOnly   isolated playtest without the optional Aru saves
param([switch]$NoBuild, [switch]$NewGameOnly)
$ErrorActionPreference = "Stop"
. "$PSScriptRoot\common.ps1"

$root = Get-RepoRoot
if (-not $NoBuild) { Invoke-SCons }
$game = Join-Path $root "game"

# A DLL older than the simulation sources would ship an interface that calls
# methods the old core lacks: the globe and maps then render blank.
$dll = Get-Item (Join-Path $game "bin\societas_sim.windows.template_debug.x86_64.dll")
# A checked test build also writes objects here, without changing the extension's sources.
$newest = Get-ChildItem (Join-Path $root "sim\core"), (Join-Path $root "sim\bindings") -Recurse -File -Exclude *.o | Sort-Object LastWriteTime -Descending | Select-Object -First 1
if ($newest.LastWriteTime -gt $dll.LastWriteTime) {
    throw "The simulation DLL ($($dll.LastWriteTime)) is older than $($newest.FullName) ($($newest.LastWriteTime)). Build it first (tools/build.ps1)."
}
$out = Join-Path $root "build\playtest"
if ($NewGameOnly) {
    # Never pick up a partial set of stories left by an earlier export.
    $out = Join-Path $root "build\new-game"
}
New-Item -ItemType Directory -Force $out | Out-Null

$godot = Get-GodotPath
& $godot --headless --path $game --export-pack "Windows Desktop" (Join-Path $out "Societas.pck") 2>&1 | Out-Null
if ($LASTEXITCODE -ne 0 -or -not (Test-Path (Join-Path $out "Societas.pck"))) { throw "Export failed: no Societas.pck" }

Copy-Item (Get-GodotPath -Windowed) (Join-Path $out "Societas.exe") -Force
Copy-Item $godot (Join-Path $out "Societas.console.exe") -Force
& "$PSScriptRoot\set-exe-icon.ps1" -Exe (Join-Path $out "Societas.exe")
Copy-Item (Join-Path $game "bin\societas_sim.windows.template_debug.x86_64.dll") $out -Force
if ($NewGameOnly) {
    # Keep this player's saves and preferences separate across launches and re-exports.
    @'
[application]
config/use_custom_user_dir=true
config/custom_user_dir_name="SocietasNewGamePlaytest"
'@ | Set-Content (Join-Path $out "override.cfg") -Encoding ascii
} else {
    & $godot --headless --path $game --script (Join-Path $PSScriptRoot "first_rains.gd")
    if ($LASTEXITCODE -ne 0) { throw "Failed to prepare Stories of the Aru" }
}
Write-Host "Playtest build: $out\Societas.exe"
