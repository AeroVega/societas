# Ruins That Remain: writes the scripted history's paused saves (seed 22 from the start of Part 2,
# watching: build/peoples_apart_y600, _y900 and _y1100.societas, from the same native generator
# Peoples You Can Tell Apart used) and captures the ruins in them, windowed at 1920 x 1080 on High
# (stills saved 1600 px wide), then runs the view-side check. Tool runs save to the game's own
# tool_saves folder, never the player's.
#   tools/ruins-that-remain.ps1 -Shots <dir>                  build, write the saves, capture every stage into <dir>
#   tools/ruins-that-remain.ps1 -Shots <dir> -Stages check    only the listed stages (comma separated)
#   tools/ruins-that-remain.ps1 -NoBuild ...                  use the existing build
#   tools/ruins-that-remain.ps1                               build and write the saves only
# Stages and the save each runs on (game/scripts/ruin_shots.gd):
#   inventory  y1100  the marks by cause, material and land
#   causes     y600   the youngest ruin of each cause, close, and its tip
#   ageing     y600   four real sites every 100 years for 400 years (the save plays on)
#   resettled  y900   a ruin with a later people's town beside it, and its tip
#   regional   y1100  regional views with ruins and living places, labels on and off
#   check      y1100  every ruin is laid out, can be pointed at and traces to a record; again 200 years later
# A stage that does not finish in -TimeoutSeconds is stopped and fails. A stage that finds a problem exits 1.
param([switch]$NoBuild, [string]$Shots = "", [string]$Stages = "inventory,causes,ageing,resettled,regional,check", [int]$TimeoutSeconds = 900)
$ErrorActionPreference = "Stop"
. "$PSScriptRoot\common.ps1"

$root = Get-RepoRoot
$saves = @{ inventory = "y1100"; causes = "y600"; ageing = "y600"; resettled = "y900"; regional = "y1100"; check = "y1100" }
if (-not $NoBuild) {
    Invoke-SCons
    Invoke-SCons -Arguments @("tests")
}
$needed = @("y600", "y900", "y1100") | ForEach-Object { Join-Path $root "build\peoples_apart_$_.societas" }
if ($needed | Where-Object { -not (Test-Path $_) }) {
    Push-Location $root
    try {
        # The native tests run from the repository root; this writes the saves.
        & (Join-Path $root "build\sim_tests.exe") "-tc=peoples you can tell apart: write*" --no-skip | Out-Null
        if ($LASTEXITCODE -ne 0) { throw "could not write the scripted history's saves" }
    } finally {
        Pop-Location
    }
}
if (-not $Shots) { return }

$game = Join-Path $root "game"
$out = if ([System.IO.Path]::IsPathRooted($Shots)) { $Shots } else { [System.IO.Path]::GetFullPath((Join-Path $root $Shots)) }
New-Item -ItemType Directory -Force $out | Out-Null
$godot = Get-GodotPath
& $godot --headless --path $game --import 2>&1 | Out-Null
$failed = @()
foreach ($stage in $Stages.Split(",")) {
    $save = Join-Path $root "build\peoples_apart_$($saves[$stage]).societas"
    # Windowed (the headless viewport is 64 px). Stopped at the time limit: a script error can leave Godot waiting.
    $p = Start-Process -FilePath $godot -NoNewWindow -PassThru -ArgumentList @("--path", "`"$game`"", "--resolution", "1920x1080", "--graphics=2",
        "--", "--ruin-shots=`"$out`"", "--save=`"$save`"", "--stage=$stage")
    $null = $p.Handle
    if (-not $p.WaitForExit($TimeoutSeconds * 1000)) {
        Stop-Process -Id $p.Id -Force -ErrorAction SilentlyContinue
        Write-Host "FAIL  ${stage}: no exit within $TimeoutSeconds s"
        $failed += $stage
    } elseif ($p.ExitCode -ne 0) {
        Write-Host "FAIL  ${stage}: exit code $($p.ExitCode)"
        $failed += $stage
    }
}
Get-ChildItem $out -Filter "*.png" | Select-Object Name, Length | Format-Table
if ($failed) { throw "failed stages: $($failed -join ', ')" }
