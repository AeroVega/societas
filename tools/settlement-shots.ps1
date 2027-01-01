# Runs the settlement capture driver (game/scripts/settlement_shots.gd) on a saved world.
#   tools/settlement-shots.ps1 -Save <path.societas> [-Out build/settlements] [-Stage shots|survey|water|ground|flight]
#                              [-Views tools/settlement-views.json] [-Group <id>] [-Only <prefix>] [-Film]
#                              [-Game <other checkout>/game] [-TimeoutMinutes 15] [-Advance <years> [-Keep <path>]]
# -Groups 325,991 also writes the plans of those places with the survey. -Game points at another checkout, for matched pictures of two builds. The survey's sites.json goes to
# tools/settlement-spread.py. -Advance runs the world on before the capture, and -Keep saves that later world.
# -Cast "tool,lat,lon" casts weather first (0 rain, 1 clear skies, 4 monsoon ...), for Mana the save must hold.
# -Graphics 0, 1 or 2 takes the pictures on Low, Medium or High, for this run only.
param(
    [Parameter(Mandatory = $true)][string]$Save,
    [string]$Out = "build/settlements",
    [ValidateSet("shots", "survey", "water", "ground", "flight")][string]$Stage = "shots",
    [string]$Views = "tools/settlement-views.json",
    [int]$Group = -1,
    [string]$Groups = "",
    [string]$Only = "",
    [string]$Game = "",
    [switch]$Film,
    [string]$Cast = "",
    [double]$Advance = 0,
    [string]$Keep = "",
    [ValidateSet("", "0", "1", "2")][string]$Graphics = "",
    [int]$TimeoutMinutes = 15,
    [switch]$NoGpuLock)
$ErrorActionPreference = "Stop"
. "$PSScriptRoot\common.ps1"
$root = Get-RepoRoot
if (-not $Game) { $Game = Join-Path $root "game" }
$outDir = [System.IO.Path]::GetFullPath([System.IO.Path]::Combine($root, $Out))
$savePath = (Resolve-Path $Save).Path
$viewsPath = [System.IO.Path]::GetFullPath([System.IO.Path]::Combine($root, $Views))
New-Item -ItemType Directory -Force $outDir | Out-Null
$arguments = @("--path", "`"$Game`"", "--resolution", "1920x1080", "--", "`"--settlement-shots=$outDir`"",
    "`"--save=$savePath`"", "--stage=$Stage", "`"--views=$viewsPath`"")
if ($Group -ge 0) { $arguments += "--group=$Group" }
if ($Groups) { $arguments += "--groups=$Groups" }
if ($Only) { $arguments += "--only=$Only" }
if ($Graphics) { $arguments += "--graphics=$Graphics" }
if ($Film) { $arguments += "--film" }
if ($Cast) { $arguments += "--cast=$Cast" }
if ($Advance -gt 0) { $arguments += "--advance=$Advance" }
if ($Keep) { $arguments += "`"--keep=$([System.IO.Path]::GetFullPath([System.IO.Path]::Combine($root, $Keep)))`"" }
$log = Join-Path $outDir "$Stage.log"
$exitCode = Invoke-WithGpuLock -Label "settlement-shots ($Stage)" -NoLock:$NoGpuLock -Body {
    $clock = [System.Diagnostics.Stopwatch]::StartNew()
    $p = Start-Process -FilePath (Get-GodotPath) -PassThru -NoNewWindow -ArgumentList $arguments -RedirectStandardOutput $log -RedirectStandardError "$log.err"
    $null = $p.Handle      # keeps the exit code readable
    # A script error leaves Godot open: one that keeps a script from loading ends the run, and every run has a limit.
    while (-not $p.WaitForExit(1000)) {
        $broken = Select-String -Path "$log.err" -Pattern "SCRIPT ERROR: (Parse|Compile) Error" | Select-Object -First 1
        if ($broken) {
            $p.Kill()
            throw "A script does not load (new classes need a headless --import first): $($broken.Line)"
        }
        # An error in the capture script itself ends its run without closing the game.
        $stopped = Select-String -Path "$log.err" -Pattern "^\s+at: \w+ \(res://scripts/settlement_shots\.gd:\d+\)" -Context 1, 0 | Select-Object -First 1
        if ($stopped) {
            $p.Kill()
            throw "The capture stopped: $($stopped.Context.PreContext) $($stopped.Line.Trim())"
        }
        if ($clock.Elapsed.TotalMinutes -gt $TimeoutMinutes) {
            $p.Kill()
            throw "The capture ran past $TimeoutMinutes minutes: see $log"
        }
    }
    Get-Content $log | Select-String "^(SETTLEMENTS|TIMING|settlement shots|saved|flight)"
    Write-Host "TIMING process ms=$($clock.ElapsedMilliseconds)"
    Get-Content "$log.err" | Select-String "SCRIPT ERROR|settlement shots" | Select-Object -First 10
    return $p.ExitCode
}
exit $exitCode
