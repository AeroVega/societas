# Shared helpers for the tools scripts. Dot-source it:  . "$PSScriptRoot\common.ps1"
#
# Get-GodotPath     finds the Godot 4.8 executable (one place for the lookup).
# Get-ComputeJobs   picks a local -j / -Workers count that backs off when another build, test or Godot run is active.
# Invoke-SCons      runs SCons from the repository root with the MinGW flags and contention-aware -j.
# Invoke-WithGpuLock serializes local windowed Godot captures and benchmarks on a named OS mutex.
# Write-StageTime   prints how long a test stage took, and warns when it has grown.

$script:RepoRoot = (Resolve-Path (Join-Path $PSScriptRoot "..")).Path

function Get-RepoRoot { return $script:RepoRoot }

# Finds Godot. Order: the GODOT environment variable, the standard install
# folder, then Godot_v*_console.exe on the PATH. -Windowed returns the
# windowed build next to the console build (for the interactive demo).
function Get-GodotPath {
    param([switch]$Windowed)
    $candidates = @()
    if ($env:GODOT) { $candidates += $env:GODOT }
    $candidates += "C:\Program Files (x86)\Godot\Godot_v4.8-stable_win64_console.exe"
    foreach ($dir in ($env:PATH -split ";")) {
        if ($dir -and (Test-Path $dir)) {
            $found = Get-ChildItem -Path $dir -Filter "Godot_v*_console.exe" -ErrorAction SilentlyContinue | Select-Object -First 1
            if ($found) { $candidates += $found.FullName }
        }
    }
    foreach ($c in $candidates) {
        if (Test-Path $c) {
            $version = & $c --version 2>$null | Select-Object -First 1
            if ($version -notmatch '^(\d+)\.(\d+)' -or [int]$Matches[1] -lt 4 -or ([int]$Matches[1] -eq 4 -and [int]$Matches[2] -lt 8)) { continue }
            if ($Windowed) {
                $win = $c -replace "_console\.exe$", ".exe"
                if (Test-Path $win) { return $win }
            }
            return $c
        }
    }
    throw "Godot 4.8 or newer not found. Set the GODOT environment variable to Godot_v4.8-stable_win64_console.exe."
}

# Finds a way to run SCons: scons on the PATH, else the Python launcher.
function Get-SConsCommand {
    $scons = Get-Command scons -ErrorAction SilentlyContinue
    # The leading comma keeps the one-element array: PowerShell would unroll it
    # to a string, and $cmd[0] would then be the first character of the path.
    if ($scons) { return ,@($scons.Source) }
    foreach ($ver in @("-3.12", "-3.13", "-3")) {
        & py $ver -c "import SCons" 2>$null
        if ($LASTEXITCODE -eq 0) { return @("py", $ver, "-m", "SCons") }
    }
    throw "SCons not found. Install it with: py -m pip install scons"
}

function Ensure-MinGWOnPath {
    if (Get-Command g++ -ErrorAction SilentlyContinue) { return }
    foreach ($dir in @("C:\msys64\ucrt64\bin", "C:\msys64\mingw64\bin", "C:\ProgramData\mingw64\mingw64\bin")) {
        if (Test-Path (Join-Path $dir "g++.exe")) {
            $env:PATH = "$dir;$env:PATH"
            return
        }
    }
}

# Prints a test stage's time beside its usual one (tools/stage-times.json), and warns
# when it took over 1.5 times as long: ordinary runs differ by less. Never fails a run,
# since a busy machine is slow too.
function Write-StageTime {
    param([string]$Stage, [double]$Seconds)
    $where = if ($env:GITHUB_ACTIONS) { "ci" } else { "local" }
    $usual = (Get-Content (Join-Path $PSScriptRoot "stage-times.json") -Raw | ConvertFrom-Json).$Stage.$where
    if (-not $usual) {
        Write-Host ("TIMING {0}: {1:n0} s (no usual time in tools/stage-times.json)" -f $Stage, $Seconds)
        return
    }
    Write-Host ("TIMING {0}: {1:n0} s (usually up to {2} s)" -f $Stage, $Seconds, $usual)
    if ($Seconds -le 1.5 * $usual) { return }
    $text = "{0} took {1:n0} s, usually up to {2} s. If the machine was not busy, find what became slower." -f $Stage, $Seconds, $usual
    if ($env:GITHUB_ACTIONS) { Write-Host "::warning title=Slow test stage::$text" }
    else { Write-Host "  SLOW  $text" -ForegroundColor Yellow }
}

# True when another heavy local build, native test or Godot process is running.
function Test-LocalComputeBusy {
    $busy = Get-Process -Name "cc1plus", "g++", "ld", "sim_tests", "sim_tests_checked", "Godot_v*" -ErrorAction SilentlyContinue |
        Where-Object { $_.Id -ne $PID }
    return (@($busy).Count -gt 0)
}

# Picks a job/worker count for SCons or parallel tests. Full count in CI; locally
# leaves headroom for the host and backs off when another agent's build/test/Godot
# run is active. SOCIETAS_JOBS overrides when set to a positive integer.
function Get-ComputeJobs {
    param(
        [int]$IdleCap = 0,
        [double]$IdleFraction = 0.75,
        [double]$BusyFraction = 0.375,
        [string]$Label = "jobs")
    $logical = [Math]::Max([Environment]::ProcessorCount, 1)
    if ($env:GITHUB_ACTIONS) {
        if ($IdleCap -gt 0) { return [Math]::Min($logical, $IdleCap) }
        return $logical
    }
    if ($env:SOCIETAS_JOBS -match '^\d+$' -and [int]$env:SOCIETAS_JOBS -gt 0) {
        return [int]$env:SOCIETAS_JOBS
    }
    $idle = [Math]::Max(2, [int][Math]::Ceiling($logical * $IdleFraction))
    if ($IdleCap -gt 0) { $idle = [Math]::Min($idle, $IdleCap) }
    if (Test-LocalComputeBusy) {
        $busy = [Math]::Max(2, [int][Math]::Floor($logical * $BusyFraction))
        if ($IdleCap -gt 0) { $busy = [Math]::Min($busy, [Math]::Max(2, [int][Math]::Floor($IdleCap / 2))) }
        $busy = [Math]::Min($busy, $idle)
        if ($busy -lt $idle) {
            Write-Host "Note: another build, test or Godot process is active; using $busy $Label (set SOCIETAS_JOBS or pass -Workers to override)."
        }
        return $busy
    }
    return $idle
}

# Serializes local GPU-rendered Godot captures and benchmarks on a kernel-managed
# named mutex so concurrent agents queue cleanly instead of contending on one GPU
# and corrupting frame timings. Skipped in CI or when -NoLock / SOCIETAS_NO_GPU_LOCK=1.
function Invoke-WithGpuLock {
    param(
        [Parameter(Mandatory = $true)][string]$Label,
        [Parameter(Mandatory = $true)][scriptblock]$Body,
        [int]$TimeoutSeconds = 900,
        [switch]$NoLock)
    if ($NoLock -or $env:GITHUB_ACTIONS -or $env:SOCIETAS_NO_GPU_LOCK -eq "1") {
        return (& $Body)
    }
    $mutex = New-Object System.Threading.Mutex($false, "Local\SocietasGpuLock")
    $acquired = $false
    try {
        try {
            $acquired = $mutex.WaitOne(0)
        } catch [System.Threading.AbandonedMutexException] {
            Write-Host "Note: recovered local GPU lock after a previous run exited unexpectedly."
            $acquired = $true
        }
        if (-not $acquired) {
            $waitClock = [System.Diagnostics.Stopwatch]::StartNew()
            Write-Host "Waiting for another Societas GPU capture or benchmark to finish ($Label)..."
            try {
                $acquired = $mutex.WaitOne($TimeoutSeconds * 1000)
            } catch [System.Threading.AbandonedMutexException] {
                Write-Host "Note: recovered local GPU lock after a previous run exited unexpectedly."
                $acquired = $true
            }
            if (-not $acquired) {
                throw "Timed out after $TimeoutSeconds s waiting for the local GPU lock (Local\SocietasGpuLock). Pass -NoGpuLock or set SOCIETAS_NO_GPU_LOCK=1 to bypass."
            }
            Write-Host ("Acquired local GPU lock for {0} after {1:n0} s." -f $Label, $waitClock.Elapsed.TotalSeconds)
        }
        return (& $Body)
    } finally {
        if ($acquired) {
            try { $mutex.ReleaseMutex() } catch { }
        }
        $mutex.Dispose()
    }
}

function Invoke-SCons {
    param([string[]]$Arguments = @(), [int]$Jobs = 0)
    Ensure-MinGWOnPath
    $cmd = Get-SConsCommand
    $exe = $cmd[0]
    $rest = @()
    if ($cmd.Length -gt 1) { $rest = $cmd[1..($cmd.Length - 1)] }
    if ($Jobs -le 0) { $Jobs = Get-ComputeJobs -Label "SCons jobs" }
    Push-Location $script:RepoRoot
    try {
        & $exe @rest platform=windows use_mingw=yes "-j$Jobs" @Arguments
        if ($LASTEXITCODE -ne 0) { throw "SCons failed with exit code $LASTEXITCODE" }
    } finally {
        Pop-Location
    }
}
