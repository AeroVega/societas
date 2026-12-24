# Opens a bug bundle (game/scripts/playtest/bug_bundle.gd): the world it holds, paused, at the reported view
# with the same settings, window and layers.
#   tools/open-bundle.ps1 -Bundle <folder>                   to look round
#   tools/open-bundle.ps1 -Bundle <folder> -Shot again.png   takes the picture again and quits; compare it with
#                                                            the bundle's screenshot.png
# -Game points at another checkout's game folder, for the same view in another build.
param(
    [Parameter(Mandatory = $true)][string]$Bundle,
    [string]$Shot = "",
    [string]$Game = "",
    [int]$TimeoutMinutes = 5)
$ErrorActionPreference = "Stop"
. "$PSScriptRoot\common.ps1"
$root = Get-RepoRoot
if (-not $Game) { $Game = Join-Path $root "game" }
$folder = (Resolve-Path $Bundle).Path
$arguments = @("--path", "`"$Game`"", "--", "`"--bundle=$folder`"")
if ($Shot) { $arguments += "`"--shot=$([System.IO.Path]::GetFullPath([System.IO.Path]::Combine((Get-Location).Path, $Shot)))`"" }
$p = Start-Process -FilePath (Get-GodotPath) -PassThru -NoNewWindow -ArgumentList $arguments
$null = $p.Handle      # keeps the exit code readable
if (-not $Shot) { exit 0 }
# A script error leaves Godot open, so a picture has a time limit.
if (-not $p.WaitForExit($TimeoutMinutes * 60000)) {
    $p.Kill()
    throw "The picture took more than $TimeoutMinutes minutes"
}
exit $p.ExitCode
