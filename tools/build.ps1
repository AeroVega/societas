# Builds the GDExtension (default) and, with -Tests, builds and runs the native tests.
#   tools/build.ps1            extension into game/bin/
#   tools/build.ps1 -Tests     also build and run build/sim_tests
param([switch]$Tests, [string[]]$TestArgs = @())
$ErrorActionPreference = "Stop"
. "$PSScriptRoot\common.ps1"

Invoke-SCons
if ($Tests) {
    Invoke-SCons -Arguments @("tests")
    & (Join-Path (Get-RepoRoot) "build\sim_tests.exe") @TestArgs
    if ($LASTEXITCODE -ne 0) { throw "native tests failed" }
}
