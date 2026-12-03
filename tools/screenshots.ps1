# Captures the documentation screenshot set into docs/sprints/01-vertical-slice/
# (PNG, tracked by Git LFS).
#   tools/screenshots.ps1 [-Out docs/sprints/01-vertical-slice] [-NoBuild]
param([string]$Out = "docs/sprints/01-vertical-slice", [switch]$NoBuild)
$ErrorActionPreference = "Stop"
. "$PSScriptRoot\common.ps1"

if (-not $NoBuild) { Invoke-SCons }
$godot = Get-GodotPath
$root = Get-RepoRoot
$game = Join-Path $root "game"
$outDir = [System.IO.Path]::GetFullPath((Join-Path $root $Out))
New-Item -ItemType Directory -Force $outDir | Out-Null
& $godot --headless --path $game --import 2>&1 | Out-Null
Start-Process -FilePath $godot -Wait -NoNewWindow -ArgumentList @(
    "--path", $game, "--resolution", "1920x1080", "--", "--shots=$outDir", "--settle=60")
Get-ChildItem $outDir -Filter *.png | Select-Object Name, Length | Format-Table
