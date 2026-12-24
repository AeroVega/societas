# Runs all of build/sim_tests.exe, split over several processes. Exits non-zero if any part fails.
#   powershell -NoProfile -ExecutionPolicy Bypass -File tools/native-tests.ps1 [-Workers n]
#       [-Shard i -Shards n] [-Exe path] [-Include pattern] [-Exclude pattern]
# -Shard runs the i-th of n shares of the tests (CI gives each its own runner; together they
# run every test once). -Include and -Exclude are doctest -tc and -tce test name filters.
# The tests marked "timed" (TEST_SUITE) check how long work takes, so they run last, on their
# own: beside the others they would time the machine's load.
param(
    [int]$Workers = [Math]::Min([Environment]::ProcessorCount, 12),
    [int]$Shard = 1,
    [int]$Shards = 1,
    [string]$Exe = "build\sim_tests.exe",
    [string]$Include = "",
    [string]$Exclude = "")
$ErrorActionPreference = "Stop"
. "$PSScriptRoot\common.ps1"

$root = Get-RepoRoot
$exePath = Join-Path $root $Exe
if ($Shard -lt 1 -or $Shard -gt $Shards) { throw "-Shard must be from 1 to -Shards ($Shards), not $Shard" }
# Quoted, or a name pattern with spaces would reach doctest in pieces.
$filters = @()
if ($Include) { $filters += "`"-tc=$Include`"" }
if ($Exclude) { $filters += "`"-tce=$Exclude`"" }
$Workers = [Math]::Max($Workers, 1)

# How many tests the filter leaves, so that the parts are sure to cover them all.
function Get-TestCount([string]$Filter, [int]$Least) {
    $counted = $(if ($Include) { "-tc=$Include" }), $(if ($Exclude) { "-tce=$Exclude" }) | Where-Object { $_ }
    $said = (& $exePath --count $Filter @counted) -join "`n"
    if ($LASTEXITCODE -ne 0 -or $said -notmatch 'passing the current filters:\s*(\d+)' -or [int]$Matches[1] -lt $Least) {
        throw "could not count the native tests ($Filter): $said"
    }
    return [int]$Matches[1]
}

function Start-Part([string]$Name, [string[]]$Arguments) {
    $log = [System.IO.Path]::GetTempFileName()
    $err = [System.IO.Path]::GetTempFileName()
    $p = Start-Process -FilePath $exePath -ArgumentList ($Arguments + $filters) -WorkingDirectory $root -NoNewWindow -PassThru `
        -RedirectStandardOutput $log -RedirectStandardError $err
    $null = $p.Handle  # cached now, or ExitCode reads empty after the process ends
    return [pscustomobject]@{ Name = $Name; Process = $p; Log = $log; Err = $err; Began = Get-Date }
}

# Shows a finished part's output, and says whether it passed.
function Complete-Part($Part) {
    $Part.Process.WaitForExit()
    $code = $Part.Process.ExitCode
    Write-Host ""
    Write-Host ("--- Native tests, {0}: exit code {1}, {2:n0} s" -f $Part.Name, $code, ((Get-Date) - $Part.Began).TotalSeconds)
    Get-Content $Part.Log, $Part.Err | Out-Host
    Remove-Item $Part.Log, $Part.Err -ErrorAction SilentlyContinue
    return $code -eq 0
}

$count = Get-TestCount "-tse=timed" 1
$timed = Get-TestCount "-ts=timed" 0
# Many more parts than workers: one that draws the long tests doesn't hold up the rest.
# Shards deal the parts out in turn, so each gets long and short ones.
$size = [int][Math]::Ceiling($count / [Math]::Min($count, 12 * $Workers * $Shards))
$waiting = New-Object System.Collections.Queue
$dealt = 0
$mine = 0
for ($first = 1; $first -le $count; $first += $size) {
    $last = [Math]::Min($first + $size - 1, $count)
    if ($dealt % $Shards -eq $Shard - 1) {
        $waiting.Enqueue(@($first, $last))
        $mine += $last - $first + 1
    }
    $dealt++
}
# The timed tests all go to the first shard.
if ($Shard -ne 1) { $timed = 0 }
Write-Host "Native tests, shard $Shard of ${Shards}: $mine of $count in $($waiting.Count) parts, $Workers at a time, then $timed timed ones alone"

$began = Get-Date
$failed = @()
$running = @()
try {
    while ($waiting.Count -gt 0 -or $running.Count -gt 0) {
        while ($waiting.Count -gt 0 -and $running.Count -lt $Workers) {
            $r = $waiting.Dequeue()
            $running += Start-Part "$($r[0]) to $($r[1])" @("-tse=timed", "--first=$($r[0])", "--last=$($r[1])")
        }
        Start-Sleep -Milliseconds 100
        $done = @($running | Where-Object { $_.Process.HasExited })
        $running = @($running | Where-Object { $done -notcontains $_ })
        foreach ($part in $done) { if (-not (Complete-Part $part)) { $failed += $part.Name } }
    }
    if ($timed -gt 0) {
        $running = @(Start-Part "timed" @("-ts=timed"))
        if (-not (Complete-Part $running[0])) { $failed += "timed" }
        $running = @()
    }
} finally {
    # Stopped partway: leave none of our own processes behind.
    $running | Where-Object { -not $_.Process.HasExited } | ForEach-Object { $_.Process.Kill() }
}

Write-Host ""
Write-Host ("Native tests took {0:n0} s" -f ((Get-Date) - $began).TotalSeconds)
if ($failed) {
    Write-Host "  FAIL  native tests, parts: $($failed -join '; ')"
    exit 1
}
Write-Host "  ok    all $($mine + $timed) native tests passed"
exit 0
