# Headless Godot smoke test: imports the project once (which registers the
# extension), checks that every script compiles (game/tests/scripts_test.gd),
# then runs game/tests/smoke_test.gd. Exit code 0 on pass.
#   tools/smoke-test.ps1 [-NoBuild] [-Only smoke,opening,audio,flow]
# -Only runs the named tests (CI splits them over runners); the default is all four.
# The script check always runs first: it takes seconds, the flow test minutes.
# Then runs game/tests/opening_test.gd, game/tests/audio_test.gd, and game/tests/flow_test.gd through the play scene (headless).
# Sprint 12 (review section 4): each run's output, stderr included, is
# captured and scanned; a "SCRIPT ERROR:" or "Parse Error:" fails the test even
# when the script's own checks pass.
param([switch]$NoBuild, [string[]]$Only = @("smoke", "opening", "audio", "flow"))
$ErrorActionPreference = "Stop"
. "$PSScriptRoot\common.ps1"

# -File passes "smoke,opening" as one string.
$Only = @($Only -split ",")
$unknown = @($Only | Where-Object { @("smoke", "opening", "audio", "flow") -notcontains $_ })
if ($unknown) { throw "-Only takes smoke, opening, audio and flow, not $($unknown -join ', ')" }

if (-not $NoBuild) { Invoke-SCons }
$godot = Get-GodotPath
$game = Join-Path (Get-RepoRoot) "game"
Write-Host "Godot: $godot"

# Runs Godot with the arguments and returns its output and exit code. A script
# error can stop a test script before it quits: Godot then waits forever. So it is
# stopped after the time limit, and the exit code is 98.
function Invoke-Godot {
    param([string[]]$Arguments, [int]$TimeoutSeconds)
    $log = [System.IO.Path]::GetTempFileName()
    $err = [System.IO.Path]::GetTempFileName()
    $clock = [System.Diagnostics.Stopwatch]::StartNew()
    try {
        $p = Start-Process -FilePath $godot -ArgumentList $Arguments -NoNewWindow -PassThru `
            -RedirectStandardOutput $log -RedirectStandardError $err
        $null = $p.Handle  # cached now, or ExitCode reads empty after the process ends
        $timedOut = -not $p.WaitForExit($TimeoutSeconds * 1000)
        if ($timedOut) { Stop-Process -Id $p.Id -Force -ErrorAction SilentlyContinue; $p.WaitForExit() }
        $text = (Get-Content $log -Raw) + "`n" + (Get-Content $err -Raw)
        $code = if ($timedOut) { 98 } else { $p.ExitCode }
        return [pscustomobject]@{ Text = $text; Code = $code; TimedOut = $timedOut; Seconds = $clock.Elapsed.TotalSeconds }
    } finally {
        Remove-Item $log, $err -ErrorAction SilentlyContinue
    }
}

# Runs a test, shows its output and returns its exit code, or 99 when the
# output holds a script error.
function Invoke-GodotChecked {
    param([string]$Name, [string[]]$Arguments, [int]$TimeoutSeconds)
    $run = Invoke-Godot $Arguments $TimeoutSeconds
    Write-Host $run.Text
    if ($run.TimedOut) {
        Write-Host "  FAIL  ${Name}: no exit within $TimeoutSeconds s"
        return $run.Code
    }
    Write-StageTime $Name $run.Seconds
    $bad = $run.Text -split "`n" | Where-Object { $_ -match "SCRIPT ERROR:|Parse Error:" }
    if ($bad) {
        $bad | ForEach-Object { Write-Host "  FAIL  ${Name}: $_" }
        return 99
    }
    # On the CI runner Godot has crashed (0xC0000005) while shutting down
    # after the script printed PASS. The script's verdict stands then; a
    # crash before PASS still fails.
    if ($run.Code -eq -1073741819 -and ($run.Text -split "`n" | Where-Object { $_.Trim() -eq "PASS" })) {
        Write-Host "Note: ${Name} printed PASS, then Godot crashed at shutdown (0xC0000005); counted as passed."
        return 0
    }
    return $run.Code
}

# The import only prepares the project; its exit code is not part of the
# test (on the CI runner it has exited 0xC0000005 after importing). Shown,
# not checked, and the script ends with its own exit code below. An import
# that never ends does fail the run.
$importLimit = 300
$import = Invoke-Godot @("--headless", "--path", "`"$game`"", "--import") $importLimit
if ($import.TimedOut) {
    Write-Host $import.Text
    Write-Host "  FAIL  import: no exit within $importLimit s"
    exit $import.Code
}
if ($import.Code -ne 0) { Write-Host "Note: the import exited with $($import.Code)" }
Write-StageTime "import" $import.Seconds
$code = Invoke-GodotChecked "script check" @("--headless", "--path", "`"$game`"", "--script", "res://tests/scripts_test.gd") 120
if ($code -ne 0) { Write-Host "Script check failed ($code)"; exit $code }
# The held brush's clock, a second or so: the same at any frame rate.
$code = Invoke-GodotChecked "brush test" @("--headless", "--path", "`"$game`"", "--script", "res://tests/brush_test.gd") 120
if ($code -ne 0) { Write-Host "Brush test failed ($code)"; exit $code }
if ($Only -contains "smoke") {
    $code = Invoke-GodotChecked "smoke test" @("--headless", "--path", "`"$game`"", "--script", "res://tests/smoke_test.gd") 300
    if ($code -ne 0) { Write-Host "Smoke test failed ($code)"; exit $code }
}
# The title, the new-game page and the formation film: a watched, a skipped and a
# reduced-motion run hand over the same planet.
if ($Only -contains "opening") {
    $code = Invoke-GodotChecked "opening test" @("--headless", "--path", "`"$game`"", "--script", "res://tests/opening_test.gd") 400
    if ($code -ne 0) { Write-Host "Opening test failed ($code)"; exit $code }
}
# Headless dummy-driver audio check: looping beds, rain layers, wind, score stems, mute and clipping.
if ($Only -contains "audio") {
    $code = Invoke-GodotChecked "audio test" @("--headless", "--path", "`"$game`"", "--script", "res://tests/audio_test.gd", "--", "--check-audio") 180
    if ($code -ne 0) { Write-Host "Audio test failed ($code)"; exit $code }
}
# The play scene, scripted: time, undo, save slots, loading, autosave. Uses
# its own save folder (user://test_saves/flow_<process id>), never the player's.
# It takes about 5 minutes on the CI runner.
if ($Only -contains "flow") {
    $code = Invoke-GodotChecked "flow test" @("--headless", "--path", "`"$game`"", "--", "--flow", "--settle=10") 900
    if ($code -ne 0) { Write-Host "Flow test failed ($code)"; exit $code }
}
Write-Host "Smoke test passed"
exit 0
