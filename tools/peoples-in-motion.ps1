# The sprint 9 walkthrough, "peoples in motion": builds, writes the
# walkthrough's two saves (the default world, seed 1, watching from the start
# of Part 2, saved paused at year 100 and year 510, from a native generator:
# build/peoples_in_motion_y100.societas and _y510.societas), then opens one
# in the game, paused. The game's saves from that run go to the tool runs'
# own folder (user://tool_saves/), never the player's.
#   tools/peoples-in-motion.ps1                    build, write the saves, play from year 100 (a people drifting apart)
#   tools/peoples-in-motion.ps1 -War               play from year 510 (its war of the old history, at year 519, no longer begins there: Dec 7, 2026)
#   tools/peoples-in-motion.ps1 -NoBuild           use the existing build
#   tools/peoples-in-motion.ps1 -Shots <dir>       capture the sprint's screenshots instead (2560 x 1417, windowed)
param([switch]$NoBuild, [switch]$War, [string]$Shots = "")
$ErrorActionPreference = "Stop"
. "$PSScriptRoot\common.ps1"

$root = Get-RepoRoot
if (-not $NoBuild) {
    Invoke-SCons
    Invoke-SCons -Arguments @("tests")
}
Push-Location $root
try {
    # The native tests run from the repository root; these write the saves.
    & (Join-Path $root "build\sim_tests.exe") "-tc=peoples in motion: write*" --no-skip | Out-Null
    if ($LASTEXITCODE -ne 0) { throw "could not write the walkthrough's saves" }
    & (Join-Path $root "build\sim_tests.exe") "-tc=the world remembers: write the late save*" --no-skip | Out-Null
    if ($LASTEXITCODE -ne 0) { throw "could not write the late save" }
} finally {
    Pop-Location
}
$early = Join-Path $root "build\peoples_in_motion_y100.societas"
$late = Join-Path $root "build\peoples_in_motion_y510.societas"
$remembers = Join-Path $root "build\world_remembers_y620.societas"
$game = Join-Path $root "game"
& (Get-GodotPath) --headless --path $game --import 2>&1 | Out-Null
if ($Shots) {
    $out = if ([System.IO.Path]::IsPathRooted($Shots)) { $Shots } else { [System.IO.Path]::GetFullPath((Join-Path $root $Shots)) }
    New-Item -ItemType Directory -Force $out | Out-Null
    foreach ($run in @(@("interface", $remembers), @("borders", $remembers), @("trace", $remembers), @("split", $early), @("war", $late))) {
        & (Get-GodotPath) --path $game --resolution 2560x1417 -- "--motion-shots=$out" "--save=$($run[1])" "--stage=$($run[0])" --settle=60
    }
    Get-ChildItem $out -Filter "*.png" | Select-Object Name, Length | Format-Table
} else {
    $save = if ($War) { $late } else { $early }
    Write-Host "Opening $save"
    Start-Process -FilePath (Get-GodotPath -Windowed) -ArgumentList @("--path", $game, "--", "--open=$save")
}
