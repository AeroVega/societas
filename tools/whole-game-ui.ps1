# Whole-game UI, stage 1: the Chronicles slice, ready to play.
#   tools/whole-game-ui.ps1          opens the save, paused over Hilim (year 1101)
#   tools/whole-game-ui.ps1 -Check   plays the journey by itself, with real clicks: checks and captures in build/whole-game-ui/
# The save is only read. Anything saved while playing goes to the tool runs' own
# folder (user://tool_saves), never to your saves.
param([switch]$Check, [switch]$NoBuild)
$ErrorActionPreference = "Stop"
. "$PSScriptRoot\common.ps1"

$root = Get-RepoRoot
$game = Join-Path $root "game"
$save = Join-Path $root "docs\sprints\peoples-you-can-tell-apart\peoples_apart_y1100.societas"
if (-not (Test-Path $save) -or (Get-Item $save).Length -lt 100000) {
    throw "The save is not downloaded. Run: git lfs pull --include docs/sprints/peoples-you-can-tell-apart/peoples_apart_y1100.societas"
}
if (-not $NoBuild) { Invoke-SCons }
$godot = Get-GodotPath
& $godot --headless --path $game --import | Out-Null
if ($Check) {
    $out = Join-Path $root "build\whole-game-ui"
    & $godot --path $game -- "--slice-shots=$out" "--save=$save" --stage=journey --window=1920x1080
    exit $LASTEXITCODE
}
Start-Process -FilePath (Get-GodotPath -Windowed) -ArgumentList @("--path", "`"$game`"", "--", "`"--open=$save`"", "--chronicles", "--look-group=88")
