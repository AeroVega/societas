# Development only: opens a curated world with the experimental model of early peoples, or the same world as the game
# itself would have it (docs/sprints/dawn-of-peoples.md, "Playing it").
#   tools/dawn-demo.ps1                              the worlds, and what to look for in each
#   tools/dawn-demo.ps1 -World <name> [-Year 0]      the experimental model, from its first people or a later year
#   tools/dawn-demo.ps1 -World <name> -Control       the game's own rules, same planet, same first people
#   tools/dawn-demo.ps1 -World <name> -Phase7        the model as it was before its ecology was looked into
#   tools/dawn-demo.ps1 -Seed <n> ...                any other seed
#   tools/dawn-demo.ps1 -World <name> -Year 200 -Shots <folder> [-Advance 25,25]   pictures of both, instead of playing;
#                                                    -Advance then plays the last one on, in years, and takes it again
# Each world names the year it is best opened at. Opened there, the view starts at the community its note is about.
# The first opening of a world makes it (about 20 s for year 0, up to a few minutes for a late year) and keeps it in
# build/dawn-demo. Your saves and settings are not touched: a run like this has files of its own.
param(
    [string]$World = "",
    [long]$Seed = -1,
    [ValidateRange(0, 1000)][int]$Year = 0,
    [switch]$Control,
    [switch]$Phase7,
    [switch]$NoBuild,
    [switch]$MakeOnly,
    [string]$Shots = "",
    [string]$Advance = "")
$ErrorActionPreference = "Stop"
. "$PSScriptRoot\common.ps1"
$root = Get-RepoRoot
$worlds = Get-Content (Join-Path $root "tools\dawn-worlds.json") -Raw | ConvertFrom-Json
if (-not $World -and $Seed -lt 0) {
    foreach ($w in $worlds) { "{0,-10} seed {1,-4} year {2,-4} {3}" -f $w.name, $w.seed, $w.year, $w.look_for }
    exit 0
}
if ($Seed -ge 0 -and $Seed -ge 2001 -and $Seed -le 2012) { throw "seeds 2001 to 2012 were the confirmation's, run once: they are not made again" }
$model = if ($Phase7) { "all" } else { "refined" }
if ($World) {
    $w = $worlds | Where-Object { $_.name -eq $World }
    if (-not $w) { throw "no world named '$World': one of $(($worlds | ForEach-Object { $_.name }) -join ', ')" }
    $Seed = $w.seed
}
# The community to open on: the one the world's note is about, where there is one, or the first of all.
$look = if ($World -and -not $Control -and -not $Phase7 -and $Year -eq $w.year) { $w.look } else { 0 }
if (-not $NoBuild) { Invoke-SCons -Arguments @("extension", "research") }
$runner = Join-Path $root "build\societas_research.exe"
$folder = Join-Path $root "build\dawn-demo"
New-Item -ItemType Directory -Force $folder | Out-Null
# Named by the runner's own commit too, so that a world made by an older build is not opened by mistake.
$commit = ((& $runner --identity) | ConvertFrom-Json).commit.Substring(0, 8)

function Get-World([bool]$Experimental) {
    $kind = if ($Experimental) { $model } else { "game" }
    $save = Join-Path $folder "seed$Seed-$kind-year$Year-$commit.societas"
    if (-not (Test-Path $save)) {
        Write-Host "Making seed $Seed ($kind) up to year $Year..."
        $arguments = @("--seed", $Seed, "--years", [Math]::Max($Year, 1), "--sample-every", 500, "--grid-level", 8, "--threads", 2,
            "--metrics", "population,early", "--data", (Join-Path $root "game\assets\terrain\worn_land.bin"),
            $(if ($Year -eq 0) { "--save-start" } else { "--save-end" }), "$save.part")
        if ($Experimental) { $arguments += @("--dawn", $model) }
        & $runner @arguments | Out-Null
        if ($LASTEXITCODE -ne 0) { throw "the runner failed ($LASTEXITCODE)" }
        Move-Item "$save.part" $save
    }
    return $save
}

$game = Join-Path $root "game"
if ($Shots) {
    $out = [System.IO.Path]::GetFullPath([System.IO.Path]::Combine($root, $Shots))
    New-Item -ItemType Directory -Force $out | Out-Null
    $name = if ($World) { $World } else { "seed$Seed" }
    $saves = "${name}:$(Get-World $true)"
    if (-not $Advance) { $saves += ",${name}-game:$(Get-World $false)" }
    & (Get-GodotPath) --headless --path $game --import 2>&1 | Out-Null
    $code = Invoke-WithGpuLock -Label "dawn-demo shots" -Body {
        $arguments = @("--path", "`"$game`"", "--resolution", "1920x1080", "--", "`"--dawn-shots=$out`"", "`"--saves=$saves`"")
        if ($Advance) { $arguments += "--advance=$Advance" }
        $p = Start-Process -FilePath (Get-GodotPath) -PassThru -NoNewWindow -ArgumentList $arguments -RedirectStandardOutput "$out\$name.log" -RedirectStandardError "$out\$name.log.err"
        $null = $p.Handle      # keeps the exit code readable
        if (-not $p.WaitForExit(600000)) { $p.Kill(); throw "The capture ran past 10 minutes: see $out\$name.log" }
        return $p.ExitCode
    }
    Get-Content "$out\$name.log" | Select-String "^(saved|DAWN)"
    Get-Content "$out\$name.log.err" | Select-String "SCRIPT ERROR" -Context 0, 2 | Select-Object -First 5
    exit $code
}
$save = Get-World (-not $Control)
Write-Host $save
if ($MakeOnly) { exit 0 }
& (Get-GodotPath) --headless --path $game --import 2>&1 | Out-Null
Start-Process -FilePath (Get-GodotPath -Windowed) -ArgumentList @("--path", "`"$game`"", "--", "`"--open=$save`"", "--chronicles", "--look-group=$look")
