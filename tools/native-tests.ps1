# Runs all of build/sim_tests.exe, split over several processes. Exits non-zero if any part fails.
#   powershell -NoProfile -ExecutionPolicy Bypass -File tools/native-tests.ps1 [-Workers n]
#       [-Shard i -Shards n] [-Exe path] [-Include pattern] [-Exclude pattern] [-Stage name]
# -Shard runs the i-th of n shares of the tests (CI gives each its own runner; together they
# run every test once). -Include and -Exclude are doctest -tc and -tce test name filters.
# -Stage names the run in stage-times.json, which holds its usual time (by default the whole suite).
# The tests named in long-tests.txt each get a part of their own, started first.
# The tests marked "timed" (TEST_SUITE) check how long work takes, so they run last, on their
# own: beside the others they would time the machine's load.
param(
    [int]$Workers = 0,
    [int]$Shard = 1,
    [int]$Shards = 1,
    [string]$Exe = "build\sim_tests.exe",
    [string]$Include = "",
    [string]$Exclude = "",
    [string]$Stage = $(if (-not $Include -and -not $Exclude) { "native tests" } else { "" }))
$ErrorActionPreference = "Stop"
. "$PSScriptRoot\common.ps1"

$root = Get-RepoRoot
$exePath = Join-Path $root $Exe
if ($Shard -lt 1 -or $Shard -gt $Shards) { throw "-Shard must be from 1 to -Shards ($Shards), not $Shard" }
if ($Workers -le 0) {
    $Workers = Get-ComputeJobs -IdleCap 12 -IdleFraction 1.0 -BusyFraction 0.375 -Label "test workers"
}
$Workers = [Math]::Max($Workers, 1)

# How many tests the filters leave, so that the parts are sure to cover them all.
function Get-TestCount([string[]]$Filters, [int]$Least) {
    $said = (& $exePath --count @Filters) -join "`n"
    if ($LASTEXITCODE -ne 0 -or $said -notmatch 'passing the current filters:\s*(\d+)' -or [int]$Matches[1] -lt $Least) {
        throw "could not count the native tests ($Filters): $said"
    }
    return [int]$Matches[1]
}

# doctest splits a filter at commas, so a comma inside a test's name is escaped.
function Format-Name([string]$TestName) { return $TestName.Replace(",", "\,") }

function Start-Part([string]$Name, [string[]]$Arguments) {
    # Quoted, or a name with spaces would reach doctest in pieces.
    $quoted = @($Arguments | ForEach-Object { "`"$_`"" })
    $log = [System.IO.Path]::GetTempFileName()
    $err = [System.IO.Path]::GetTempFileName()
    $p = Start-Process -FilePath $exePath -ArgumentList $quoted -WorkingDirectory $root -NoNewWindow -PassThru `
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
    $text = Get-Content $Part.Log, $Part.Err
    $text | Out-Host
    $script:inconclusive += @($text | Where-Object { $_ -match "^INCONCLUSIVE" })
    Remove-Item $Part.Log, $Part.Err -ErrorAction SilentlyContinue
    return $code -eq 0
}

$included = @(if ($Include) { "-tc=$Include" })
$excluded = @(if ($Exclude) { $Exclude })

# The long tests among those the filters leave.
$long = @(Get-Content (Join-Path $PSScriptRoot "long-tests.txt") -Encoding UTF8 |
    Where-Object { $_ -and -not $_.StartsWith("#") } |
    Where-Object {
        $name = $_
        (-not $Include -or @($Include -split "," | Where-Object { $name -like $_ })) -and
        -not @($Exclude -split "," | Where-Object { $name -like $_ })
    })
# The rest run in ranges, with the long ones left out.
$without = @($long | ForEach-Object { Format-Name $_ }) + $excluded
$rest = $included + @(if ($without) { "-tce=$($without -join ',')" })

$all = Get-TestCount (@("-tse=timed") + $included + @(if ($excluded) { "-tce=$excluded" })) 1
$count = Get-TestCount (@("-tse=timed") + $rest) 1
if ($all - $count -ne $long.Count) {
    throw "long-tests.txt: $($long.Count) names should match one test each, but they match $($all - $count). Was a test renamed?"
}
$timedFilters = @("-ts=timed") + $included + @(if ($excluded) { "-tce=$excluded" })
$timed = Get-TestCount $timedFilters 0

$waiting = New-Object System.Collections.Queue
$mine = 0
# The long tests first, dealt 1 2 3 3 2 1 ...: they are listed longest first.
for ($i = 0; $i -lt $long.Count; $i++) {
    $turn = $i % (2 * $Shards)
    if ([Math]::Min($turn, 2 * $Shards - 1 - $turn) -eq $Shard - 1) {
        $waiting.Enqueue(@($long[$i], @("-tse=timed", "-tc=$(Format-Name $long[$i])")))
        $mine++
    }
}
# Many more parts than workers: one that draws slow tests doesn't hold up the rest.
# Shards deal the parts out in turn.
$size = [int][Math]::Ceiling($count / [Math]::Min($count, 12 * $Workers * $Shards))
$dealt = 0
for ($first = 1; $first -le $count; $first += $size) {
    $last = [Math]::Min($first + $size - 1, $count)
    if ($dealt % $Shards -eq $Shard - 1) {
        $waiting.Enqueue(@("$first to $last", (@("-tse=timed", "--first=$first", "--last=$last") + $rest)))
        $mine += $last - $first + 1
    }
    $dealt++
}
# The timed tests all go to the first shard.
if ($Shard -ne 1) { $timed = 0 }
Write-Host "Native tests, shard $Shard of ${Shards}: $mine of $all in $($waiting.Count) parts, $Workers at a time, then $timed timed ones alone"

$began = Get-Date
$failed = @()
$inconclusive = @()  # timing checks missed on a busy machine (sim/tests/sim/timing.h)
$running = @()
try {
    while ($waiting.Count -gt 0 -or $running.Count -gt 0) {
        while ($waiting.Count -gt 0 -and $running.Count -lt $Workers) {
            $next = $waiting.Dequeue()
            $running += Start-Part $next[0] $next[1]
        }
        Start-Sleep -Milliseconds 100
        $done = @($running | Where-Object { $_.Process.HasExited })
        $running = @($running | Where-Object { $done -notcontains $_ })
        foreach ($part in $done) { if (-not (Complete-Part $part)) { $failed += $part.Name } }
    }
    if ($timed -gt 0) {
        $running = @(Start-Part "timed" $timedFilters)
        if (-not (Complete-Part $running[0])) { $failed += "timed" }
        $running = @()
    }
} finally {
    # Stopped partway: leave none of our own processes behind.
    $running | Where-Object { -not $_.Process.HasExited } | ForEach-Object { $_.Process.Kill() }
}

Write-Host ""
$took = ((Get-Date) - $began).TotalSeconds
$share = if ($Shards -gt 1) { " $Shard/$Shards" } else { "" }
if ($Stage) { Write-StageTime "$Stage$share" $took }
else { Write-Host ("Native tests took {0:n0} s" -f $took) }
if ($inconclusive) {
    $inconclusive | ForEach-Object { Write-Host "  $_" -ForegroundColor Yellow }
    Write-Host "  Not a pass: run build/sim_tests.exe -ts=timed again on a quiet machine."
}
if ($failed) {
    Write-Host "  FAIL  native tests, parts: $($failed -join '; ')"
    exit 1
}
$but = if ($inconclusive) { ", with $($inconclusive.Count) timing checks inconclusive" } else { "" }
Write-Host "  ok    all $($mine + $timed) native tests passed$but"
exit 0
