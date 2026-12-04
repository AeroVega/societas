# Renders the review kit into docs/sprints/02-planet-you-can-shape/: the
# default seed and every template in True colour and each overlay, from two
# sides, with REVIEW.md holding the checklist; then the sprint's screens
# (title, New game, geological time, developer mode, the save menu).
#   tools/review-kit.ps1 [-Out docs/sprints/02-planet-you-can-shape] [-NoBuild]
param([string]$Out = "docs/sprints/02-planet-you-can-shape", [switch]$NoBuild)
$ErrorActionPreference = "Stop"
. "$PSScriptRoot\common.ps1"

if (-not $NoBuild) { Invoke-SCons }
$godot = Get-GodotPath
$root = Get-RepoRoot
$game = Join-Path $root "game"
$outDir = [System.IO.Path]::GetFullPath((Join-Path $root $Out))
New-Item -ItemType Directory -Force $outDir | Out-Null
& $godot --headless --path $game --import 2>&1 | Out-Null
$res = @("--resolution", "1600x900")
function Invoke-Godot([string[]]$GodotArgs) {
    Start-Process -FilePath $godot -Wait -NoNewWindow -ArgumentList $GodotArgs
}
# Templates and the default seed.
Invoke-Godot (@("--path", $game) + $res + @("--", "--kit=$outDir", "--settle=30"))
# The sprint's screens.
Invoke-Godot (@("--path", $game) + $res + @("--", "--ui-shot=$outDir/screen_title.png"))
Invoke-Godot (@("--path", $game, "res://scenes/new_game.tscn") + $res + @("--", "--ui-shot=$outDir/screen_new_game.png"))
Invoke-Godot (@("--path", $game) + $res + @("--", "--shot=$outDir/screen_geological_time.png", "--speed=9",
    "--params=orbit_ratio:1.02", "--seconds=6"))
Invoke-Godot (@("--path", $game) + $res + @("--", "--shot=$outDir/screen_developer_mode.png", "--dev",
    "--view=25,20,1.9"))
Invoke-Godot (@("--path", $game) + $res + @("--", "--shot=$outDir/screen_save_menu.png", "--menu=save"))
Get-ChildItem $outDir -Include *.png, *.jpg -Recurse | Measure-Object -Property Length -Sum |
    ForEach-Object { Write-Host ("{0} images, {1:N1} MB in {2}" -f $_.Count, ($_.Sum / 1MB), $outDir) }
