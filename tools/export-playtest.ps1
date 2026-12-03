# Builds a standalone playtest folder at build/playtest: Societas.exe (the
# Godot runtime), Societas.pck (the game) and the simulation DLL. Double-click
# Societas.exe to play; Societas.console.exe shows the log.
# No export templates are needed: the Godot binary loads the .pck that shares
# its name.
#   tools/export-playtest.ps1            build if sources changed, then export
#   tools/export-playtest.ps1 -NoBuild   export the existing build
param([switch]$NoBuild)
$ErrorActionPreference = "Stop"
. "$PSScriptRoot\common.ps1"

$root = Get-RepoRoot
if (-not $NoBuild) { Invoke-SCons }
$game = Join-Path $root "game"
$out = Join-Path $root "build\playtest"
New-Item -ItemType Directory -Force $out | Out-Null

$godot = Get-GodotPath
& $godot --headless --path $game --export-pack "Windows Desktop" (Join-Path $out "Societas.pck") 2>&1 | Out-Null
if (-not (Test-Path (Join-Path $out "Societas.pck"))) { throw "Export failed: no Societas.pck" }

Copy-Item (Get-GodotPath -Windowed) (Join-Path $out "Societas.exe") -Force
Copy-Item $godot (Join-Path $out "Societas.console.exe") -Force
Copy-Item (Join-Path $game "bin\societas_sim.windows.template_debug.x86_64.dll") $out -Force
Write-Host "Playtest build: $out\Societas.exe"
