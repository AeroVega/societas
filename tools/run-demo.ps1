# One-command launch: builds the extension if needed, then opens the demo.
#   tools/run-demo.ps1            build if sources changed, then run
#   tools/run-demo.ps1 -NoBuild   run with the existing build
param([switch]$NoBuild)
$ErrorActionPreference = "Stop"
. "$PSScriptRoot\common.ps1"

if (-not $NoBuild) {
    if (-not (Test-Path (Join-Path (Get-RepoRoot) "extern\godot-cpp\SConstruct"))) {
        Push-Location (Get-RepoRoot)
        git submodule update --init
        Pop-Location
    }
    Invoke-SCons  # incremental: a no-op when nothing changed
}
$godot = Get-GodotPath -Windowed
$game = Join-Path (Get-RepoRoot) "game"
if (-not (Test-Path (Join-Path $game ".godot\extension_list.cfg"))) {
    # First run: import once so Godot registers the extension and scripts.
    & (Get-GodotPath) --headless --path $game --import 2>&1 | Out-Null
}
Start-Process -FilePath $godot -ArgumentList @("--path", $game)
