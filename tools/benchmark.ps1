# Frame-rate benchmark at 2560 x 1440 (fullscreen on a 1440p monitor): flies
# the camera around the default planet at several time speeds and writes
# average and 1%-low frame rates plus sim tick times to a JSON report.
#   tools/benchmark.ps1 [-Out build/benchmark.json] [-NoBuild] [-Windowed] [-Profile] [-Part2Only] [-Part2Save <save>]
#                       [-StartAt <lat,lon>] [-TimeoutSeconds <n>] [-SocietyView <0..8>] [-FollowTop]
#                       [-Only <text>] [-SegmentSeconds <n>] [-NoGpuLock]
# Sprint 14: a full run is 21 segments of 15 s and the two entries to Part 2, about 8 minutes.
# -Only runs just the segments whose label holds the text (for example "regional", "close-up",
# "Part 2"), and -SegmentSeconds shortens each segment (3 to 60; the 1% low is noisier under 10).
# Use both to check one view in a minute; run the whole benchmark to report a number.
# -SocietyView shows one of Part 2's society views throughout, and -FollowTop follows the largest
# peoples and places so the outliner keeps the ledger's rows building (A Ledger for a Growing World).
# -Part2Save runs Part 2's segments from a save instead of a fresh commit
# (sprint 8: build/world_remembers_y620.societas, the late game with old
# village sites, written by the native tool test "the world remembers: write the late save").
param([string]$Out = "build/benchmark.json", [switch]$NoBuild, [switch]$Windowed, [switch]$Profile, [switch]$Part2Only, [string]$Part2Save = "", [string]$Only = "", [int]$SegmentSeconds = 0, [string]$StartAt = "", [int]$SocietyView = -1, [switch]$FollowTop, [ValidateRange(1, 2147483)][int]$TimeoutSeconds = 1200, [switch]$NoGpuLock)
$ErrorActionPreference = "Stop"
. "$PSScriptRoot\common.ps1"

if (-not $NoBuild) { Invoke-SCons }
$godot = Get-GodotPath
$root = Get-RepoRoot
$game = Join-Path $root "game"
$outPath = if ([System.IO.Path]::IsPathRooted($Out)) { [System.IO.Path]::GetFullPath($Out) } else { [System.IO.Path]::GetFullPath((Join-Path $root $Out)) }
New-Item -ItemType Directory -Force (Split-Path $outPath) | Out-Null
& $godot --headless --path $game --import 2>&1 | Out-Null
$godotArgs = @("--path", "`"$game`"", "--resolution", "2560x1440")
if (-not $Windowed) { $godotArgs += "--fullscreen" }
$tempReport = Join-Path (Split-Path $outPath) (".benchmark-{0}.json" -f [guid]::NewGuid())
$godotArgs += @("--", "`"--benchmark=$tempReport`"", "--settle=60")
if ($Part2Only -or $Part2Save) { $godotArgs += "--part2-only" }
if ($Profile) { $godotArgs += "--profile" }
if ($Only) { $godotArgs += "`"--only=$Only`"" }
if ($StartAt) { $godotArgs += "--start-at=$StartAt" }
if ($SocietyView -ge 0) { $godotArgs += "--society-view=$SocietyView" }
if ($FollowTop) { $godotArgs += "--follow-top" }
if ($SegmentSeconds -gt 0) { $godotArgs += "--segment-seconds=$SegmentSeconds" }
if ($Part2Save) {
    $save = if ([System.IO.Path]::IsPathRooted($Part2Save)) { $Part2Save } else { [System.IO.Path]::GetFullPath((Join-Path $root $Part2Save)) }
    $godotArgs += "`"--part2-save=$save`""
}
$benchTimeout = $TimeoutSeconds
$r = Invoke-WithGpuLock -Label "benchmark" -NoLock:$NoGpuLock -Body {
    try {
        $p = Start-Process -FilePath $godot -ArgumentList $godotArgs -PassThru -NoNewWindow
        $null = $p.Handle
        if (-not $p.WaitForExit($benchTimeout * 1000)) {
            Stop-Process -Id $p.Id -Force -ErrorAction SilentlyContinue
            $p.WaitForExit()
            throw "benchmark timed out after $benchTimeout seconds; prior report preserved"
        }
        if ($p.ExitCode -ne 0) { throw "benchmark exited with code $($p.ExitCode); prior report preserved" }
        if (-not (Test-Path -LiteralPath $tempReport)) { throw "benchmark produced no report; prior report preserved" }
        $parsed = Get-Content -LiteralPath $tempReport -Raw | ConvertFrom-Json
        if (-not $parsed.overall -or -not $parsed.segments -or @($parsed.segments).Count -eq 0) { throw "benchmark produced an incomplete report; prior report preserved" }
        Move-Item -LiteralPath $tempReport -Destination $outPath -Force
        return $parsed
    } finally {
        Remove-Item -LiteralPath $tempReport -Force -ErrorAction SilentlyContinue
    }
}
Write-Host ("{0} | {1} | viewport {2}" -f $r.cpu, $r.gpu, $r.viewport)
foreach ($s in $r.segments) {
    Write-Host ("{0,-32} avg {1,7:N1} fps   1% low {2,7:N1} fps   max {3,6:N1} ms   sim tick {4,5:N1} ms" -f `
        $s.label, $s.avg_fps, $s.low_1pct_fps, $s.max_frame_ms, $s.sim_tick_ms_avg)
}
Write-Host ("overall                          avg {0,7:N1} fps   1% low {1,7:N1} fps" -f $r.overall.avg_fps, $r.overall.low_1pct_fps)
Write-Host "Report: $outPath"
