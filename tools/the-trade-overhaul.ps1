# The sprint 11 walkthrough, "the trade overhaul": builds, writes the
# walkthrough's saves from one seeded run of the default world (seed 1,
# watching from the start of Part 2, each saved paused by the native tool
# "the trade overhaul: write the walkthrough's saves"):
#   build/trade_y400_before_boats.societas  before any route goes by sea
#   build/trade_y418_sea_open.societas      a sea crossing open (timber to the dry plain)
#   build/trade_y420_storms.societas        two years into a storm spell forced on the sea at year 418
# then opens one in the game, paused. The game's saves from that run go to
# the tool runs' own folder (user://tool_saves/), never the player's.
#   tools/the-trade-overhaul.ps1                    build, write the saves, play from the open crossing (year 418)
#   tools/the-trade-overhaul.ps1 -Stage before      ... from year 400, before boats
#   tools/the-trade-overhaul.ps1 -Stage storms      ... from year 420, the storms
#   tools/the-trade-overhaul.ps1 -NoBuild           use the existing build and saves
#   tools/the-trade-overhaul.ps1 -Shots <dir>       capture the sprint's screenshots instead (2560 x 1417, windowed)
param([switch]$NoBuild, [string]$Stage = "open", [string]$Shots = "")
$ErrorActionPreference = "Stop"
. "$PSScriptRoot\common.ps1"

$root = Get-RepoRoot
$saves = @{
    "before" = Join-Path $root "build\trade_y400_before_boats.societas"
    "open"   = Join-Path $root "build\trade_y418_sea_open.societas"
    "storms" = Join-Path $root "build\trade_y420_storms.societas"
}
if (-not $saves.ContainsKey($Stage)) { throw "Stage must be before, open or storms" }
if (-not $NoBuild) {
    Invoke-SCons
    Invoke-SCons -Arguments @("tests")
}
if (-not $NoBuild -or -not (Test-Path $saves[$Stage])) {
    Push-Location $root
    try {
        # The native tests run from the repository root; this writes the saves.
        & (Join-Path $root "build\sim_tests.exe") "-tc=the trade overhaul: write*" --no-skip | Out-Null
        if ($LASTEXITCODE -ne 0) { throw "could not write the walkthrough's saves" }
    } finally {
        Pop-Location
    }
}
$game = Join-Path $root "game"
& (Get-GodotPath) --headless --path $game --import 2>&1 | Out-Null
if ($Shots) {
    $out = if ([System.IO.Path]::IsPathRooted($Shots)) { $Shots } else { [System.IO.Path]::GetFullPath((Join-Path $root $Shots)) }
    New-Item -ItemType Directory -Force $out | Out-Null
    foreach ($s in @("before", "open", "storms")) {
        & (Get-GodotPath) --path $game --resolution 2560x1417 -- "--trade-shots=$out" "--save=$($saves[$s])" "--stage=$s" --settle=60
    }
    Get-ChildItem $out -Filter "*.png" | Select-Object Name, Length | Format-Table
} else {
    Write-Host "Opening $($saves[$Stage])"
    Start-Process -FilePath (Get-GodotPath -Windowed) -ArgumentList @("--path", $game, "--", "--open=$($saves[$Stage])")
}
