# The five showcase pictures (docs/sprints/showcase/views.json), 1920 x 1080 on High:
#   tools/beauty-shots.ps1                         writes build/showcase/<name>.png
#   tools/beauty-shots.ps1 -Out build/after        the same views of a changed build, elsewhere
#   tools/beauty-shots.ps1 -Only 1-orbit           some of them (names, comma-separated)
#   tools/beauty-shots.ps1 -Legacy                 with --legacy-surface, the look before December 2026
#   tools/beauty-shots.ps1 -Timing                 one window at a time, so the frame times it prints can be compared
#   tools/beauty-shots.ps1 -Views docs/sprints/showcase/more-views.json    peaks, storm, night, forest, coast
#   tools/beauty-shots.ps1 -Graphics 0             on Low (0), Medium (1) or High (2)
# Needs a built and imported game (tools/world-surface.ps1 -Prepare). Opens one
# window per save, side by side, and fails if a picture was not written.
param([string]$Out = "build/showcase", [string]$Only = "", [string]$Views = "docs/sprints/showcase/views.json", [int]$Graphics = 2, [switch]$Legacy, [switch]$Timing)
$ErrorActionPreference = "Stop"
. "$PSScriptRoot\common.ps1"
$root = Get-RepoRoot
$godot = Get-GodotPath
$views = $(if ([IO.Path]::IsPathRooted($Views)) { $Views } else { Join-Path $root $Views })
$dir = [IO.Path]::GetFullPath($(if ([IO.Path]::IsPathRooted($Out)) { $Out } else { Join-Path $root $Out }))
New-Item -ItemType Directory -Force -Path $dir | Out-Null
$shots = (Get-Content -Raw -LiteralPath $views | ConvertFrom-Json).shots
if ($Only) { $shots = $shots | Where-Object { ($Only -split ",") -contains $_.name } }
$started = Get-Date
$runs = foreach ($save in ($shots.save | Sort-Object -Unique)) {
    $file = Join-Path $root "docs\sprints\world-presentation\$save.societas"
    $flags = @("--path", "`"$root\game`"", "--windowed", "--resolution", "1920x1080", "--disable-vsync", "--log-file", "`"$dir\$save.log`"", "--",
        "--graphics=$Graphics", "--settle=4", "`"--save=$file`"", "`"--beauty-shots=$dir`"", "`"--views=$views`"")
    if ($Only) { $flags += "--only=$Only" }
    if ($Legacy) { $flags += "--legacy-surface" }
    $run = Start-Process -FilePath $godot -ArgumentList $flags -PassThru -NoNewWindow -RedirectStandardOutput "$dir\$save.out"
    if ($Timing) { $run | Wait-Process -Timeout 240 }
    $run
}
$runs | Wait-Process -Timeout 240
# Godot can exit cleanly without a picture, so the files are the check.
$missing = $shots | Where-Object { $f = Get-Item "$dir\$($_.name).png" -ErrorAction SilentlyContinue; -not $f -or $f.LastWriteTime -lt $started }
if ($missing) { throw "Not written: $($missing.name -join ', '). See the logs in $dir" }
Select-String -Path "$dir\*.out" -Pattern "timing|streamed|still waiting|SHADER ERROR" | ForEach-Object { $_.Line }
Write-Host "Pictures in $dir"
