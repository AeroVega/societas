# Headless Godot smoke test: imports the project once (which registers the
# extension), then runs game/tests/smoke_test.gd. Exit code 0 on pass.
#   tools/smoke-test.ps1 [-NoBuild]
param([switch]$NoBuild)
$ErrorActionPreference = "Stop"
. "$PSScriptRoot\common.ps1"

if (-not $NoBuild) { Invoke-SCons }
$godot = Get-GodotPath
$game = Join-Path (Get-RepoRoot) "game"
Write-Host "Godot: $godot"
& $godot --headless --path $game --import 2>&1 | Out-Null
& $godot --headless --path $game --script res://tests/smoke_test.gd
$code = $LASTEXITCODE
if ($code -ne 0) { Write-Host "Smoke test failed ($code)"; exit $code }
Write-Host "Smoke test passed"
