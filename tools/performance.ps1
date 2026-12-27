# See docs/sprints/performance-scorecard.md. Windows PowerShell 5.1, from repo root.
param(
    [Parameter(Mandatory = $true)][string]$Out,
    [string]$Worlds = "build/scorecard-worlds",
    [ValidateRange(1, 30)][int]$Runs = 3,
    [switch]$Prepare, [switch]$Part2Play, [switch]$Pictures, [switch]$CinemaOnly, [switch]$NoBuild,
    [string]$Game = "", [string]$Baseline = ""
)
$ErrorActionPreference = "Stop"
. "$PSScriptRoot\common.ps1"
$root = Get-RepoRoot
if ($Game -and -not ($Pictures -or $CinemaOnly)) { throw "-Game only selects the project for pictures" }
if (-not $Game) { $Game = Join-Path $root "game" }
$dest = [IO.Path]::GetFullPath([IO.Path]::Combine($root, $Out))
$prefix = [IO.Path]::GetFullPath([IO.Path]::Combine($root, $Worlds, "seed1"))
if ($Baseline) {
    $Baseline = [IO.Path]::GetFullPath([IO.Path]::Combine($root, $Baseline))
    if ($Baseline -eq $dest -or !(Test-Path -LiteralPath $Baseline -PathType Container)) { throw "Specify a separate, existing baseline" }
}
$tests = Join-Path $root "build/sim_tests.exe"
$saves = @(550, 950, 1300 | ForEach-Object { "$($prefix)_y$_.societas" })
if (-not $NoBuild) { Invoke-SCons -Arguments @("extension", "tests") }
if ($Prepare) {
    foreach ($save in $saves) { if (Test-Path -LiteralPath $save) { throw "World already exists: $save" } }
    New-Item -ItemType Directory -Force (Split-Path $prefix) | Out-Null
    $values = @{ SOCIETAS_SAVE = $prefix; SOCIETAS_SAVE_AT = "550,950,1300"; SOCIETAS_YEARS = "1300"; SOCIETAS_SEED = "1" }
    $prior = @{}
    try {
        foreach ($key in $values.Keys) {
            $prior[$key] = [Environment]::GetEnvironmentVariable($key)
            [Environment]::SetEnvironmentVariable($key, $values[$key])
        }
        & $tests "-tc=towns timeline*" --no-skip
        if ($LASTEXITCODE) { throw "Could not grow the benchmark worlds" }
    } finally {
        foreach ($key in $prior.Keys) { [Environment]::SetEnvironmentVariable($key, $prior[$key]) }
    }
}
foreach ($save in $saves) { if (-not (Test-Path -LiteralPath $save -PathType Leaf)) { throw "Missing world: $save" } }
New-Item -ItemType Directory -Force $dest | Out-Null
if ($Pictures -or $CinemaOnly) {
    if (Test-Path (Join-Path $dest "first-light.png")) { throw "Use a fresh capture directory" }
    $script = Join-Path $PSScriptRoot "scorecard-scenes.gd"
    $godot = Get-GodotPath
    Invoke-WithGpuLock -Label "First Light and forest replay" -Body {
        $arguments = @("--path", ('"{0}"' -f $Game), "--resolution", "1920x1080", "--fixed-fps", "30",
            "--script", ('"{0}"' -f $script), "--", ('"{0}"' -f $dest), ('"{0}"' -f $saves[1]))
        $log = Join-Path $dest "cinema.log"
        $p = Start-Process -FilePath $godot -PassThru -NoNewWindow -ArgumentList $arguments -RedirectStandardOutput $log -RedirectStandardError "$log.err"
        $null = $p.Handle
        if (-not $p.WaitForExit(240000)) { $p.Kill(); throw "Scene capture timed out, see $log" }
        if ($p.ExitCode -ne 0 -or (Select-String -Path "$log.err" -Pattern "SCRIPT ERROR|^ERROR:")) { throw "Capture failed, see $log.err" }
        foreach ($frame in "first-light","formation-9","formation-23","formation-34","forest-8","forest-13","forest-18","forest-24","forest-29") {
            if (!(Test-Path -LiteralPath (Join-Path $dest "$frame.png"))) { throw "Missing $frame" }
        }
        Get-Content $log | Select-String "Captured|TIMING"
    }
    if ($CinemaOnly) { return }
    $id = [int](Get-Content (Join-Path $dest "village.txt"))
    $views = Join-Path $dest "views.json"
    $spec = Get-Content -Raw "$PSScriptRoot\scorecard-views.json" | ConvertFrom-Json
    foreach ($shot in $spec.shots) { if ($shot.group -eq -1) { $shot.group = $id } }
    [IO.File]::WriteAllText($views, ($spec | ConvertTo-Json -Depth 6))
    & "$PSScriptRoot\settlement-shots.ps1" -Save $saves[1] -Views $views -Out $dest -Game $Game
    if ($LASTEXITCODE) { throw "Settlement capture failed" }
    foreach ($shot in $spec.shots) {
        if ($shot.film) {
            for ($f = 0; $f -lt 30 * $shot.film; ++$f) {
                $name = "{0}/{1:d4}.jpg" -f $shot.name, $f
                if (!(Test-Path -LiteralPath (Join-Path $dest $name))) { throw "Missing $name" }
            }
        } elseif (!(Test-Path -LiteralPath (Join-Path $dest "$($shot.name).png"))) { throw "Missing $($shot.name)" }
    }
    return
}
for ($i = 1; $i -le $Runs; $i++) {
    $json = Join-Path $dest "frames-$i.json"
    if (Test-Path -LiteralPath $json) { throw "Use a fresh output directory, found $json" }
    if ($Part2Play) {
        & "$PSScriptRoot\benchmark.ps1" -NoBuild -Windowed -Profile -Part2Save $saves[1] -DismissNaming -SegmentSeconds 8 -Out $json
        continue
    }
    & "$PSScriptRoot\benchmark.ps1" -NoBuild -Windowed -Profile -Part2Save $saves[1] -IncludePart1 -SegmentSeconds 8 -Out $json
    Invoke-WithGpuLock -Label "simulation scorecard" -Body {
        py -3.12 "$PSScriptRoot\scorecard.py" native $tests (Join-Path $dest "native-$i.json") @saves
        if ($LASTEXITCODE) { throw "Native measurement failed" }
    }
}
$flags = @()
if ($Part2Play) {
    $flags += "--play"
} else {
    $observation = Join-Path $dest "observation.json"
    $script = Join-Path $PSScriptRoot "scorecard-observation.gd"
    & (Get-GodotPath) --headless --path $Game --script $script -- $saves[2] $observation
    if ($LASTEXITCODE -or !(Test-Path -LiteralPath $observation)) { throw "Observation check failed" }
}
if (-not $Baseline) { $Baseline = $dest }
py -3.12 "$PSScriptRoot\scorecard.py" compare $Baseline $dest @flags
if ($LASTEXITCODE) { throw "Scorecard failed" }
