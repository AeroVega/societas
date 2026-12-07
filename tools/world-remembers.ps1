# The sprint 8 walkthrough, "a world that remembers": builds, writes the
# walkthrough's starting save (the default world, seed 1, at year 351, from a
# native generator: build/world_remembers_y350.societas), then opens it in
# the game, paused, close up at the open land where the river is to be
# moved. The game's saves from that run go to the tool runs' own folder
# (user://tool_saves/), never the player's.
#   tools/world-remembers.ps1                 build, write the save, play
#   tools/world-remembers.ps1 -NoBuild        use the existing build
#   tools/world-remembers.ps1 -Shots <dir>    capture the walkthrough's screenshots instead (2560 x 1417, windowed)
param([switch]$NoBuild, [string]$Shots = "")
$ErrorActionPreference = "Stop"
. "$PSScriptRoot\common.ps1"

$root = Get-RepoRoot
if (-not $NoBuild) {
    Invoke-SCons
    Invoke-SCons -Arguments @("tests")
}
$save = Join-Path $root "build\world_remembers_y350.societas"
Push-Location $root
try {
    # The native tests run from the repository root; this one writes the save.
    & (Join-Path $root "build\sim_tests.exe") "-tc=the world remembers: write the walkthrough*" --no-skip | Out-Null
    if ($LASTEXITCODE -ne 0 -or -not (Test-Path $save)) { throw "could not write the walkthrough's save" }
} finally {
    Pop-Location
}
Write-Host "The walkthrough's save: $save"
$game = Join-Path $root "game"
& (Get-GodotPath) --headless --path $game --import 2>&1 | Out-Null
if ($Shots) {
    $out = if ([System.IO.Path]::IsPathRooted($Shots)) { $Shots } else { [System.IO.Path]::GetFullPath((Join-Path $root $Shots)) }
    New-Item -ItemType Directory -Force $out | Out-Null
    & (Get-GodotPath) --path $game --resolution 2560x1417 -- "--memory-shots=$out" "--save=$save" --settle=60
    Get-ChildItem $out -Filter "memory_*.png" | Select-Object Name, Length | Format-Table
} else {
    # 71239: a river valley 152 km from the homeland (the homeland moved Dec 7, 2026).
    Start-Process -FilePath (Get-GodotPath -Windowed) -ArgumentList @("--path", $game, "--", "--open=$save", "--look-cell=71239")
}
