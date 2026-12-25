# The flash check: does any part of the picture flash more than three times a second (WCAG 2.3.1)?
# Runs time at every speed the player can choose over saved views, and measures each frame drawn.
#   tools/flash-check.ps1 -Save <path.societas> [-Views tools/playtest-december-24-views.json] [-Only <prefix>] [-Speeds 5,6,9]
#                         [-Scenes impact,moon,lightning] [-Seconds 3] [-Calm] [-Out build/flash]
# -Scenes measures sudden lights instead of speeds: with impact or moon alone no save is needed. -Calm turns
# Options > Reduce flashes on. About a minute for a view at all ten speeds. Close other games first: under 25 frames a second
# the check says so, as it can miss flashes.
param(
    [string]$Save = "",
    [string]$Views = "tools/playtest-december-24-views.json",
    [string]$Only = "",
    [string]$Speeds = "",
    [string]$Scenes = "",
    [double]$Seconds = 3,
    [switch]$Calm,
    [string]$Out = "build/flash",
    [int]$TimeoutMinutes = 10,
    [switch]$NoGpuLock)
$ErrorActionPreference = "Stop"
. "$PSScriptRoot\common.ps1"
$root = Get-RepoRoot
$outDir = [System.IO.Path]::GetFullPath([System.IO.Path]::Combine($root, $Out))
New-Item -ItemType Directory -Force $outDir | Out-Null
$arguments = @("--path", "`"$(Join-Path $root 'game')`"", "--resolution", "1280x720", "--", "`"--flash-check=$outDir`"",
    "`"--views=$([System.IO.Path]::GetFullPath([System.IO.Path]::Combine($root, $Views)))`"", "--seconds=$Seconds")
if ($Save) { $arguments += "`"--save=$((Resolve-Path $Save).Path)`"" }
if ($Only) { $arguments += "--only=$Only" }
if ($Speeds) { $arguments += "--speeds=$Speeds" }
if ($Scenes) { $arguments += "--scenes=$Scenes" }
if ($Calm) { $arguments += "--calm" }
$log = Join-Path $outDir "capture.log"
Invoke-WithGpuLock -Label "flash-check" -NoLock:$NoGpuLock -Body {
    $p = Start-Process -FilePath (Get-GodotPath) -PassThru -NoNewWindow -ArgumentList $arguments -RedirectStandardOutput $log -RedirectStandardError "$log.err"
    $null = $p.Handle      # keeps the exit code readable
    if (-not $p.WaitForExit($TimeoutMinutes * 60000)) {
        $p.Kill()
        throw "The capture ran past $TimeoutMinutes minutes: see $log"
    }
    Get-Content "$log.err" | Select-String "SCRIPT ERROR|flash check|cannot" | Select-Object -First 10
    if ($p.ExitCode -ne 0) { throw "The capture failed: see $log" }
}
& py -3.12 (Join-Path $PSScriptRoot "flash_check.py") $outDir --json (Join-Path $outDir "results.json")
exit $LASTEXITCODE
