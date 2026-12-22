# Whole-game UI: ready to play, in each part of the game.
#   tools/whole-game-ui.ps1            opens the save as Chronicles, paused over Hilim (year 1101)
#   tools/whole-game-ui.ps1 -Sandbox   opens the same save as Sandbox
#   tools/whole-game-ui.ps1 -NewGame   opens the game at its title: worldbuilding, emergence and the choice of a mode
#   tools/whole-game-ui.ps1 -Check     plays worldbuilding, Sandbox and Chronicles by itself, with real clicks:
#                                      checks and captures in build/whole-game-ui/
# The save is only read. Anything saved while playing goes to the tool runs' own
# folder (user://tool_saves), never to your saves.
param([switch]$Check, [switch]$Sandbox, [switch]$NewGame, [switch]$NoBuild)
$ErrorActionPreference = "Stop"
. "$PSScriptRoot\common.ps1"

$root = Get-RepoRoot
$game = Join-Path $root "game"
$save = Join-Path $root "docs\sprints\peoples-you-can-tell-apart\peoples_apart_y1100.societas"
if (-not (Test-Path $save) -or (Get-Item $save).Length -lt 100000) {
    throw "The save is not downloaded. Run: git lfs pull --include docs/sprints/peoples-you-can-tell-apart/peoples_apart_y1100.societas"
}
if (-not $NoBuild) { Invoke-SCons }
$godot = Get-GodotPath
& $godot --headless --path $game --import | Out-Null
if ($Check) {
    $out = Join-Path $root "build\whole-game-ui"
    $failed = 0
    foreach ($stage in @(@("building"), @("sandbox", "--sandbox"), @("journey"))) {
        $name, $extra = $stage
        $log = & $godot --path $game -- "--slice-shots=$out\$name" "--save=$save" "--stage=$name" --window=1920x1080 $extra
        $log | Where-Object { $_ -match "^  |slice journey" } | Write-Host
        if (-not ($log -match "slice journey: 0 failed")) { $failed++ }
    }
    exit $failed
}
if ($NewGame) {
    # The player's own title, settings and saves folder.
    Start-Process -FilePath (Get-GodotPath -Windowed) -ArgumentList @("--path", "`"$game`"")
    exit 0
}
$mode = if ($Sandbox) { "--sandbox" } else { "--chronicles" }
Start-Process -FilePath (Get-GodotPath -Windowed) -ArgumentList @("--path", "`"$game`"", "--", "`"--open=$save`"", $mode, "--look-group=88")
