# Captures the game's current screenshot set under the ignored build directory.
#   tools/screenshots.ps1 [-Out build/screenshots] [-NoBuild] [-NoGpuLock]
param([string]$Out = "build/screenshots", [switch]$NoBuild, [switch]$NoGpuLock)
$ErrorActionPreference = "Stop"
. "$PSScriptRoot\common.ps1"

$clock = [System.Diagnostics.Stopwatch]::StartNew()
if (-not $NoBuild) { Invoke-SCons; Write-Host "TIMING build ms=$($clock.ElapsedMilliseconds)"; $clock.Restart() }
$godot = Get-GodotPath
$root = Get-RepoRoot
$game = Join-Path $root "game"
$outDir = [System.IO.Path]::GetFullPath((Join-Path $root $Out))
New-Item -ItemType Directory -Force $outDir | Out-Null
& $godot --headless --path $game --import 2>&1 | Out-Null
Write-Host "TIMING import ms=$($clock.ElapsedMilliseconds)"
Invoke-WithGpuLock -Label "screenshots" -NoLock:$NoGpuLock -Body {
    $clock.Restart()
    Start-Process -FilePath $godot -Wait -NoNewWindow -ArgumentList @(
        "--path", $game, "--resolution", "1920x1080", "--", "--shots=$outDir", "--settle=60")
    Write-Host "TIMING process ms=$($clock.ElapsedMilliseconds)"
}
Get-ChildItem $outDir -Filter *.png | Select-Object Name, Length | Format-Table
