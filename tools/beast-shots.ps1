# Pictures (and with -Film a short film) of the legendary beasts where they live (game/scripts/legends/beast_shots.gd).
#   tools/beast-shots.ps1 -Save <path.societas> [-Out build/beasts] [-Kinds furrowback,veilwing] [-Only high|far|near] [-Film] [-Flight] [-Measure] [-Charted] [-Traces] [-Told]
#                         [-Graphics 0|1|2] [-TimeoutMinutes 10]
# -Told takes the Chronicle's last entry about one instead. A kind the world does not have is set down in the nearest country that suits it. The save is only read.
param(
    [Parameter(Mandatory = $true)][string]$Save,
    [string]$Out = "build/beasts",
    [string]$Kinds = "",
    [ValidateSet("", "high", "far", "near", "none")][string]$Only = "",
    [switch]$Film,
    [switch]$Flight,
    [switch]$Measure,
    [switch]$Charted,
    [switch]$Traces,
    [switch]$Told,
    [ValidateSet("", "0", "1", "2")][string]$Graphics = "",
    [int]$TimeoutMinutes = 10,
    [switch]$NoGpuLock)
$ErrorActionPreference = "Stop"
. "$PSScriptRoot\common.ps1"
$root = Get-RepoRoot
$outDir = [System.IO.Path]::GetFullPath([System.IO.Path]::Combine($root, $Out))
New-Item -ItemType Directory -Force $outDir | Out-Null
$arguments = @("--path", "`"$(Join-Path $root 'game')`"", "--resolution", "1920x1080", "--", "`"--beast-shots=$outDir`"",
    "`"--save=$((Resolve-Path $Save).Path)`"")
if ($Kinds) { $arguments += "--kinds=$Kinds" }
if ($Only) { $arguments += "--only=$Only" }
if ($Graphics) { $arguments += "--graphics=$Graphics" }
if ($Film) { $arguments += "--film" }
if ($Flight) { $arguments += "--flight" }
if ($Measure) { $arguments += "--measure" }
if ($Charted) { $arguments += "--charted" }
if ($Traces) { $arguments += "--traces" }
if ($Told) { $arguments += "--told" }
$log = Join-Path $outDir "beasts.log"
$exitCode = Invoke-WithGpuLock -Label "beast-shots" -NoLock:$NoGpuLock -Body {
    $p = Start-Process -FilePath (Get-GodotPath) -PassThru -NoNewWindow -ArgumentList $arguments -RedirectStandardOutput $log -RedirectStandardError "$log.err"
    $null = $p.Handle      # keeps the exit code readable
    $end = (Get-Date).AddMinutes($TimeoutMinutes)
    while (-not $p.WaitForExit(1000)) {
        $broken = Select-String -Path "$log.err" -Pattern "SCRIPT ERROR|SHADER ERROR" | Select-Object -First 1
        if ($broken -or (Get-Date) -gt $end) {
            $p.Kill()
            if ($broken) { Get-Content "$log.err" | Select-Object -First 12 | Write-Host }
            throw $(if ($broken) { "A script stopped: $($broken.Line)" } else { "No result in $TimeoutMinutes minutes" })
        }
    }
    $p.ExitCode
}
Select-String -Path $log -Pattern "^BEAST|^saved|not |TIMING" | ForEach-Object { $_.Line }
exit $exitCode
