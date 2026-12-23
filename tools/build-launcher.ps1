# Builds the launcher (tools/launcher) into Societas.exe at the repository root.
# Needs Go. The result is small and committed, so players never run this.
$ErrorActionPreference = "Stop"
. "$PSScriptRoot\common.ps1"
$root = Get-RepoRoot
Push-Location (Join-Path $root "tools\launcher")
try {
    $env:GOOS = "windows"; $env:GOARCH = "amd64"; $env:CGO_ENABLED = "0"
    & go build -trimpath -ldflags "-s -w -H=windowsgui" -o (Join-Path $root "Societas.exe") .
    if ($LASTEXITCODE -ne 0) { throw "go build failed" }
} finally { Pop-Location }
& "$PSScriptRoot\set-exe-icon.ps1" -Exe (Join-Path $root "Societas.exe")
Write-Host "Built $root\Societas.exe"
