# The sprint 10 walkthrough, "a bigger hand": builds, writes the default
# world's walkthrough save (seed 1, watching from the start of Part 2, saved
# paused at year 510 by the native generator Sprint 9 added:
# build/peoples_in_motion_y510.societas), then opens it in the game, paused,
# for the land brush (E) and the salt tool (T). The game's saves from that run
# go to the tool runs' own folder (user://tool_saves/), never the player's.
#   tools/a-bigger-hand.ps1                  build, write the save, play from year 510
#   tools/a-bigger-hand.ps1 -NoBuild         use the existing build and save
#   tools/a-bigger-hand.ps1 -Shots <dir>     capture the sprint's screenshots instead (2560 x 1417, windowed):
#                                            the land, the readability layer's parts, and both tools
param([switch]$NoBuild, [string]$Shots = "")
$ErrorActionPreference = "Stop"
. "$PSScriptRoot\common.ps1"

$root = Get-RepoRoot
$save = Join-Path $root "build\peoples_in_motion_y510.societas"
if (-not $NoBuild) {
    Invoke-SCons
    Invoke-SCons -Arguments @("tests")
}
if (-not $NoBuild -or -not (Test-Path $save)) {
    Push-Location $root
    try {
        # The native tests run from the repository root; this writes the save.
        & (Join-Path $root "build\sim_tests.exe") "-tc=peoples in motion: write*" --no-skip | Out-Null
        if ($LASTEXITCODE -ne 0) { throw "could not write the walkthrough's save" }
    } finally {
        Pop-Location
    }
}
$game = Join-Path $root "game"
& (Get-GodotPath) --headless --path $game --import 2>&1 | Out-Null
if ($Shots) {
    $out = if ([System.IO.Path]::IsPathRooted($Shots)) { $Shots } else { [System.IO.Path]::GetFullPath((Join-Path $root $Shots)) }
    New-Item -ItemType Directory -Force $out | Out-Null
    foreach ($stage in @("land", "relief", "tools")) {
        & (Get-GodotPath) --path $game --resolution 2560x1417 -- "--land-shots=$out" "--save=$save" "--stage=$stage" --settle=60
    }
    Get-ChildItem $out -Filter "*.png" | Select-Object Name, Length | Format-Table
} else {
    Write-Host "Opening $save"
    Start-Process -FilePath (Get-GodotPath -Windowed) -ArgumentList @("--path", $game, "--", "--open=$save")
}
