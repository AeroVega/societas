# Builds the ordinary animals: Blender sculpts, paints, rigs and poses them (game/assets/art/src/wildlife.py),
# then Godot stores them as game/assets/art/wildlife/*.res. Name species to build only those.
#   tools/wildlife-assets.ps1 [-Only cragbuck,greatox] [-Blender <path>]
param([string[]]$Only = @(), [string]$Blender = "", [int]$Workers = 3)
$ErrorActionPreference = "Stop"
. "$PSScriptRoot\common.ps1"
$root = Split-Path $PSScriptRoot -Parent
if (-not $Blender) {
    $found = Get-Command blender -ErrorAction SilentlyContinue
    if ($found) { $Blender = $found.Source }
    else { $Blender = "${env:ProgramFiles(x86)}\Steam\steamapps\common\Blender\blender.exe" }
}
if (-not (Test-Path $Blender)) { throw "Blender not found; pass -Blender <path to blender.exe>." }
$script = Join-Path $root "game\assets\art\src\wildlife.py"
$names = @($Only | ForEach-Object { $_ -split "," } | Where-Object { $_ })
if (-not $names) { $names = @([regex]::Matches((Get-Content $script -Raw), '(?m)^(?:beast|also|dressed|feathered|finned|crawling)\("(\w+)"|^BEASTS\["(\w+)"\]') | ForEach-Object { if ($_.Groups[1].Success) { $_.Groups[1].Value } else { $_.Groups[2].Value } }) }
$jobs = for ($w = 0; $w -lt $Workers; $w++) {
    $part = @(for ($i = $w; $i -lt $names.Count; $i += $Workers) { $names[$i] })
    if ($part) { Start-Process -FilePath $Blender -ArgumentList (@("--background", "--factory-startup", "--python-exit-code", "1", "--python", "`"$script`"", "--") + $part) -NoNewWindow -PassThru }
}
foreach ($j in $jobs) { $null = $j.Handle }      # keeps each exit code readable, however soon it ends
foreach ($j in $jobs) { $j.WaitForExit(); if ($j.ExitCode -ne 0) { throw "Blender failed ($($j.ExitCode))." } }
& (Get-GodotPath) --headless --path (Join-Path $root "game") --script (Join-Path $PSScriptRoot "wildlife_assets.gd")
if ($LASTEXITCODE -ne 0) { throw "Storing the models failed." }
