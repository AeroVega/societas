# Frame-rate benchmark at 2560 x 1440 (fullscreen on a 1440p monitor): flies
# the camera around the default planet at several time speeds and writes
# average and 1%-low frame rates plus sim tick times to a JSON report.
#   tools/benchmark.ps1 [-Out build/benchmark.json] [-NoBuild] [-Windowed]
param([string]$Out = "build/benchmark.json", [switch]$NoBuild, [switch]$Windowed)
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
