# Packs the playtest build into build/Societas-windows.zip, the file the root
# Societas.exe downloads. Upload it to a GitHub release under exactly that name.
#   tools/package-release.ps1            build, export, then zip
#   tools/package-release.ps1 -NoBuild   zip the existing export
param([switch]$NoBuild)
$ErrorActionPreference = "Stop"
. "$PSScriptRoot\common.ps1"
$root = Get-RepoRoot
& "$PSScriptRoot\export-playtest.ps1" -NoBuild:$NoBuild
$play = Join-Path $root "build\playtest"
$zip = Join-Path $root "build\Societas-windows.zip"
Remove-Item $zip -ErrorAction SilentlyContinue
# The console wrapper is for developers; players get the windowed game only.
Compress-Archive -Path (Get-ChildItem $play -Exclude "Societas.console.exe").FullName -DestinationPath $zip
Write-Host "Release package: $zip"
