# Development only: opens a curated world with the experimental model of early peoples, or the same world as the game
# itself would have it (docs/sprints/dawn-of-peoples.md, "Playing it").
#   tools/dawn-demo.ps1                              the worlds, and what to look for in each
#   tools/dawn-demo.ps1 -World <name> [-Year 0]      the experimental model, from its first people or a later year
#   tools/dawn-demo.ps1 -World <name> -Control       the game's own rules, same planet, same first people
#   tools/dawn-demo.ps1 -Seed <n> ...                any other seed
# The first opening of a world makes it (about 20 s for year 0, up to a few minutes for a late year) and keeps it in
# build/dawn-demo. Your saves and settings are not touched: a run like this has files of its own.
param(
    [string]$World = "",
    [long]$Seed = -1,
    [ValidateRange(0, 1000)][int]$Year = 0,
    [switch]$Control,
    [switch]$NoBuild,
    [switch]$MakeOnly)
$ErrorActionPreference = "Stop"
. "$PSScriptRoot\common.ps1"
$root = Get-RepoRoot
$worlds = Get-Content (Join-Path $root "tools\dawn-worlds.json") -Raw | ConvertFrom-Json
if (-not $World -and $Seed -lt 0) {
    foreach ($w in $worlds) { "{0,-10} seed {1,-4} {2}" -f $w.name, $w.seed, $w.look_for }
    exit 0
}
if ($Seed -ge 0 -and $Seed -ge 2001 -and $Seed -le 2012) { throw "seeds 2001 to 2012 are held back for a confirmation campaign" }
if ($World) {
    $w = $worlds | Where-Object { $_.name -eq $World }
    if (-not $w) { throw "no world named '$World': one of $(($worlds | ForEach-Object { $_.name }) -join ', ')" }
    $Seed = $w.seed
}
if (-not $NoBuild) { Invoke-SCons -Arguments @("extension", "research") }
$runner = Join-Path $root "build\societas_research.exe"
$folder = Join-Path $root "build\dawn-demo"
New-Item -ItemType Directory -Force $folder | Out-Null
# Named by the runner's own commit too, so that a world made by an older build is not opened by mistake.
$commit = ((& $runner --identity) | ConvertFrom-Json).commit.Substring(0, 8)
$kind = if ($Control) { "game" } else { "experiment" }
$save = Join-Path $folder "seed$Seed-$kind-year$Year-$commit.societas"
if (-not (Test-Path $save)) {
    Write-Host "Making seed $Seed ($kind) up to year $Year..."
    $arguments = @("--seed", $Seed, "--years", [Math]::Max($Year, 1), "--sample-every", 500, "--grid-level", 8, "--threads", 2, "--metrics",
        "population,early", "--data", (Join-Path $root "game\assets\terrain\worn_land.bin"), $(if ($Year -eq 0) { "--save-start" } else { "--save-end" }), "$save.part")
    if (-not $Control) { $arguments += @("--dawn", "all") }
    & $runner @arguments | Out-Null
    if ($LASTEXITCODE -ne 0) { throw "the runner failed ($LASTEXITCODE)" }
    Move-Item "$save.part" $save
}
Write-Host $save
if ($MakeOnly) { exit 0 }
& (Get-GodotPath) --headless --path (Join-Path $root "game") --import 2>&1 | Out-Null
Start-Process -FilePath (Get-GodotPath -Windowed) -ArgumentList @("--path", "`"$(Join-Path $root 'game')`"", "--", "`"--open=$save`"", "--chronicles")
