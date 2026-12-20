# Launch the paused Libam comparison, or repeat its stills or flight.
param(
    [ValidateSet("Play", "Stills", "Flight")][string]$Mode = "Play",
    [switch]$Prepare
)
$ErrorActionPreference = "Stop"
. "$PSScriptRoot\common.ps1"
Push-Location (Get-RepoRoot)
try {
    $godot = Get-GodotPath
    if ($Prepare) {
        Invoke-SCons
        & $godot --headless --path game --import
        if ($LASTEXITCODE) { throw "Godot import failed" }
    }
    if ($Prepare -or !(Test-Path -LiteralPath build/libam.societas)) {
        & $godot --headless --path game --script res://tests/valley_save.gd
        if ($LASTEXITCODE) { throw "Libam save preparation failed" }
    }
    $options = @("--valley", "--graphics=2", "--settle=4")
    if ($Mode -ne "Play") {
        $out = Join-Path $PWD "build/valley-$Mode"
        $options += "--capture-valley=$out"
        if ($Mode -eq "Flight") { $options += "--flight" }
        Write-Output "Writing $out"
    }
    & $godot --windowed --resolution 1280x720 --disable-vsync --path game -- @options
    if ($LASTEXITCODE) { throw "Libam $Mode failed" }
} finally {
    Pop-Location
}
