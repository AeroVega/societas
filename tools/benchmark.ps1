# Frame-rate benchmark at 2560 x 1440 (fullscreen on a 1440p monitor): flies
# the camera around the default planet at several time speeds and writes
# average and 1%-low frame rates plus sim tick times to a JSON report.
#   tools/benchmark.ps1 [-Out build/benchmark.json] [-NoBuild] [-Windowed] [-Part2Only] [-Part2Save <save>]
#                       [-StartAt <lat,lon>]  (begin the opening there or at the nearest accepted place, e.g. "66,142", or "polar": the most poleward place that passes)
#                       [-Only <text>] [-SegmentSeconds <n>]
# Sprint 14: a full run is 21 segments of 15 s and the two entries to Part 2, about 8 minutes.
# -Only runs just the segments whose label holds the text (for example "regional", "close-up",
# "Part 2"), and -SegmentSeconds shortens each segment (3 to 60; the 1% low is noisier under 10).
# Use both to check one view in a minute; run the whole benchmark to report a number.
# -Part2Save runs Part 2's segments from a save instead of a fresh commit
# (sprint 8: build/world_remembers_y620.societas, the late game with old
# village sites, written by the native tool test "the world remembers: write the late save").
param([string]$Out = "build/benchmark.json", [switch]$NoBuild, [switch]$Windowed, [switch]$Part2Only, [string]$Part2Save = "", [string]$Only = "", [int]$SegmentSeconds = 0, [string]$StartAt = "")
$ErrorActionPreference = "Stop"
. "$PSScriptRoot\common.ps1"

if (-not $NoBuild) { Invoke-SCons }
$godot = Get-GodotPath
$root = Get-RepoRoot
$game = Join-Path $root "game"
$outPath = [System.IO.Path]::GetFullPath((Join-Path $root $Out))
New-Item -ItemType Directory -Force (Split-Path $outPath) | Out-Null
& $godot --headless --path $game --import 2>&1 | Out-Null
$args = @("--path", $game, "--resolution", "2560x1440")
if (-not $Windowed) { $args += "--fullscreen" }
$args += @("--", "--benchmark=$outPath", "--settle=60")
if ($Part2Only -or $Part2Save) { $args += "--part2-only" }
if ($Only) { $args += "--only=$Only" }
if ($StartAt) { $args += "--start-at=$StartAt" }
if ($SegmentSeconds -gt 0) { $args += "--segment-seconds=$SegmentSeconds" }
if ($Part2Save) {
    $save = if ([System.IO.Path]::IsPathRooted($Part2Save)) { $Part2Save } else { [System.IO.Path]::GetFullPath((Join-Path $root $Part2Save)) }
    $args += "--part2-save=$save"
}
$p = Start-Process -FilePath $godot -ArgumentList $args -PassThru -Wait -NoNewWindow
if (-not (Test-Path $outPath)) { throw "benchmark produced no report" }
$r = Get-Content $outPath -Raw | ConvertFrom-Json
Write-Host ("{0} | {1} | viewport {2}" -f $r.cpu, $r.gpu, $r.viewport)
foreach ($s in $r.segments) {
    Write-Host ("{0,-32} avg {1,7:N1} fps   1% low {2,7:N1} fps   max {3,6:N1} ms   sim tick {4,5:N1} ms" -f `
        $s.label, $s.avg_fps, $s.low_1pct_fps, $s.max_frame_ms, $s.sim_tick_ms_avg)
}
Write-Host ("overall                          avg {0,7:N1} fps   1% low {1,7:N1} fps" -f $r.overall.avg_fps, $r.overall.low_1pct_fps)
Write-Host "Report: $outPath"
