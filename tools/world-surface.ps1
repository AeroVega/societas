# From a fresh checkout, run once with -Prepare to build and import.
# Play leaves the game paused, with controls. Automated runs use tool saves.
param(
    [ValidateSet("Libam", "Kilapash", "Vataivei")]
    [string]$Case = "Libam",
    [ValidateSet("Play", "Stills", "Detail", "Biomes", "Overlays", "Clip", "Timing", "Pace", "Contract", "Explore")]
    [string]$Mode = "Play",
    [switch]$Legacy,
    [switch]$Prepare,
    [string]$Save,
    [int]$Crossing = -1
)
$ErrorActionPreference = "Stop"
. "$PSScriptRoot\common.ps1"
$root = Get-RepoRoot
$game = Join-Path $root "game"
$godot = Get-GodotPath
if ($Prepare) {
    Invoke-SCons
    & $godot --headless --path $game --import
    if ($LASTEXITCODE) { throw "Godot import failed ($LASTEXITCODE)" }
}
$fixtures = Join-Path $root "docs\sprints\world-presentation"
$libam = Join-Path $fixtures "libam.societas"
$planet = Join-Path $fixtures "planetwide_seed1_y1300.societas"
$flags = @()
if (-not $Legacy) { $flags += "--world-surface" }
if ($Mode -eq "Explore") {
    & $godot --path $game -- @flags
    exit $LASTEXITCODE
}
if ($Mode -eq "Contract") {
    & $godot --headless --path $game --script res://tests/surface_contract.gd -- $libam $planet
    exit $LASTEXITCODE
}
if ($Save) {
    if ($Crossing -lt 0 -and $Mode -ne "Pace") { throw "Supply -Crossing with a custom save" }
    $Save = (Resolve-Path -LiteralPath $Save).Path
} else {
    $Save = if ($Case -eq "Libam") { $libam } else { $planet }
    if ($Crossing -lt 0) {
        $Crossing = @{Libam=86213; Kilapash=70505; Vataivei=71473}[$Case]
    }
}
if ((Get-Item -LiteralPath $Save).Length -lt 1024) { throw "Check the save and run git lfs pull for the fixtures" }
$renderer = if ($Legacy) { "old" } else { "new" }
$output = Join-Path $root "build\surface\$Crossing-$renderer-$Mode"
$engine = @("--path", $game, "--windowed", "--resolution", "1280x720", "--disable-vsync")
$flags += @("--graphics=2", "--settle=4", "--save=$Save")
if ($Mode -eq "Pace") {
    $flags += @("--pace-check=6", "--home", "--zoom=0.0015")
} else {
    if ($Mode -eq "Clip") { $engine += @("--fixed-fps", "24") }
    $flags += @("--surface-replay=$output", "--crossing=$Crossing", "--mode=$($Mode.ToLowerInvariant())")
    Write-Host "Replay output in $output"
}
$capture = $Mode -in @("Stills", "Detail", "Biomes", "Overlays", "Clip")
if ($capture) {
    New-Item -ItemType Directory -Force -Path $output | Out-Null
    $log = Join-Path $output "godot.log"
    $engine += @("--log-file", $log)
}
& $godot @engine -- @flags
if ($LASTEXITCODE) { exit $LASTEXITCODE }
# Godot can render a fallback material and still exit successfully.
if ($capture -and (Select-String -LiteralPath $log -Pattern "SHADER ERROR:|Shader compilation failed" -Quiet)) {
    throw "Shader compilation failed during $Mode. See $log"
}
