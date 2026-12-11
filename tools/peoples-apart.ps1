# Peoples You Can Tell Apart: writes the scripted history's paused saves
# (seed 22 from the start of Part 2, watching: build/peoples_apart_y600, _y900
# and _y1100.societas, from a native generator) and captures each people's
# main town and the places where peoples meet, labels off, windowed at
# 1920 x 1080 on High. Tool runs save to the game's own tool_saves folder,
# never the player's.
#   tools/peoples-apart.ps1 -Shots <dir>                      build, write the saves, capture the audit and recognition stills into <dir>
#   tools/peoples-apart.ps1 -Shots <dir> -Save <file>         capture from a save already written (the committed docs/sprints/peoples-you-can-tell-apart/peoples_apart_y1100.societas)
#   tools/peoples-apart.ps1 -NoBuild ...                      use the existing build
#   tools/peoples-apart.ps1                                   build and write the saves only
param([switch]$NoBuild, [string]$Shots = "", [string]$Save = "", [string]$Stages = "audit,recognition")
$ErrorActionPreference = "Stop"
. "$PSScriptRoot\common.ps1"

$root = Get-RepoRoot
if (-not $Save) {
    if (-not $NoBuild) {
        Invoke-SCons
        Invoke-SCons -Arguments @("tests")
    }
    Push-Location $root
    try {
        # The native tests run from the repository root; this writes the saves.
        & (Join-Path $root "build\sim_tests.exe") "-tc=peoples you can tell apart: write*" --no-skip | Out-Null
        if ($LASTEXITCODE -ne 0) { throw "could not write the scripted history's saves" }
    } finally {
        Pop-Location
    }
    $Save = Join-Path $root "build\peoples_apart_y1100.societas"
}
if ($Shots) {
    $game = Join-Path $root "game"
    $out = if ([System.IO.Path]::IsPathRooted($Shots)) { $Shots } else { [System.IO.Path]::GetFullPath((Join-Path $root $Shots)) }
    New-Item -ItemType Directory -Force $out | Out-Null
    & (Get-GodotPath) --headless --path $game --import 2>&1 | Out-Null
    foreach ($stage in $Stages.Split(",")) {
        & (Get-GodotPath) --path $game --resolution 1920x1080 --graphics=2 -- "--look-shots=$out" "--save=$Save" "--stage=$stage"
    }
    Get-ChildItem $out -Filter "*.png" | Select-Object Name, Length | Format-Table
}
