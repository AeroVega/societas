# Standardized CI test suite for Societas. Runs all verification stages and
# exits non-zero on the first failure:
#   1. Source & repository hygiene (core/bindings boundary, no tracked build outputs, Git LFS payloads)
#   2. C++ build and native simulation tests
#   3. Headless Godot extension smoke test and scripted play-scene flow test
#   4. Go launcher vet and unit tests
#
# Usage:
#   powershell -NoProfile -ExecutionPolicy Bypass -File tools/ci.ps1
#   tools/ci.ps1 [-NoBuild] [-SkipGodot] [-SkipLauncher] [-SkipChecked] [-OnlyChecked] [-SkipSweep] [-OnlySweep]
# Sprint 14: GitHub runs the suite as two jobs side by side (-SkipChecked, and
# -OnlyChecked: the bounds-checked native tests alone), so the slow checked
# build and run no longer follow the rest. Neither flag: everything, as before.
# The preset sweep, which starts and runs ninety worlds, takes about as long as all the
# other native tests together, so GitHub gives it a third job (-SkipSweep, -OnlySweep).
param([switch]$NoBuild, [switch]$SkipGodot, [switch]$SkipLauncher, [switch]$SkipChecked, [switch]$OnlyChecked,
    [switch]$SkipSweep, [switch]$OnlySweep)
$ErrorActionPreference = "Stop"
. "$PSScriptRoot\common.ps1"

$root = Get-RepoRoot
$sweep = "*presets_test.cpp"
if ($OnlySweep) { $SkipGodot = $SkipLauncher = $SkipChecked = $true }

function Invoke-Stage {
    param([string]$Title, [scriptblock]$Body)
    Write-Host ""
    Write-Host "=== $Title ==="
    & $Body
}

Invoke-Stage "1. Source and repository hygiene" {
    # Enforce the sim/core <-> sim/bindings architectural boundary.
    $coreFiles = Get-ChildItem (Join-Path $root "sim\core") -Recurse -File -Include *.h,*.hpp,*.c,*.cpp
    $boundaryViolations = $coreFiles | Select-String -Pattern '^\s*#\s*include\s*[<"].*(godot_cpp|sim/bindings)'
    if ($boundaryViolations) {
        $boundaryViolations | ForEach-Object { Write-Error "$($_.Path):$($_.LineNumber): $($_.Line)" }
        throw "sim/core must not include godot_cpp or sim/bindings headers"
    }
    Write-Host "  ok    sim/core does not include Godot or bindings headers ($($coreFiles.Count) files checked)"

    # Ensure no generated build outputs or intermediates are tracked in git.
    Push-Location $root
    try {
        $tracked = & git ls-files
        if ($LASTEXITCODE -ne 0) { throw "git ls-files failed" }
    } finally {
        Pop-Location
    }
    $forbidden = $tracked | Where-Object { $_ -match '^(build/|game/bin/|\.godot/|\.sconsign\.dblite$)|.*\.(o|a|dll|pck)$' }
    if ($forbidden) {
        $forbidden | ForEach-Object { Write-Host "  FAIL  tracked build artifact: $_" }
        throw "generated files must not be tracked in git"
    }
    Write-Host "  ok    no tracked generated build files ($($tracked.Count) tracked paths checked)"

    # Close in, the world is drawn about CameraRig.world_origin, so the camera's own
    # position, frustum and projections are in drawn space, not planet space. Views must
    # use the rig's planet-space helpers (eye, frustum, screen_point, behind, view_transform).
    $viewFiles = Get-ChildItem (Join-Path $root "game\scripts") -Recurse -File -Include *.gd |
        Where-Object { $_.Name -ne "camera_rig.gd" }
    $drawnSpace = $viewFiles | Select-String -Pattern '(cam|camera)\.(global_position|get_frustum\(|unproject_position\(|is_position_behind\(|get_camera_transform\()'
    if ($drawnSpace) {
        $drawnSpace | ForEach-Object { Write-Host "  FAIL  $($_.Path):$($_.LineNumber): $($_.Line.Trim())" }
        throw "use the CameraRig planet-space helpers instead of the camera's drawn-space queries"
    }
    Write-Host "  ok    views query the camera in planet space ($($viewFiles.Count) scripts checked)"

    # Ensure Git LFS binary fixtures and templates are materialized, not pointer stubs.
    $lfsFiles = @()
    $lfsFiles += Get-ChildItem (Join-Path $root "game\assets\templates\*.png") -File
    $lfsFiles += Get-ChildItem (Join-Path $root "sim\tests\data\*.societas") -File
    if ($lfsFiles.Count -eq 0) {
        throw "expected Git LFS template or fixture files were not found"
    }
    $lfsPrefix = "version https://git-lfs.github.com/spec/v1"
    foreach ($f in $lfsFiles) {
        $buf = New-Object byte[] 64
        $fs = [System.IO.File]::OpenRead($f.FullName)
        try {
            $n = $fs.Read($buf, 0, $buf.Length)
        } finally {
            $fs.Dispose()
        }
        $head = [System.Text.Encoding]::ASCII.GetString($buf, 0, $n)
        if ($head.StartsWith($lfsPrefix)) {
            throw "Git LFS file is not pulled (pointer stub found): $($f.FullName)"
        }
    }
    Write-Host "  ok    Git LFS templates and fixtures are materialized ($($lfsFiles.Count) files checked)"

    # Ensure the Markdown documentation's relative links and anchors resolve.
    & "$PSScriptRoot\check-doc-links.ps1" -Root $root
}

Invoke-Stage "2. C++ build and native simulation tests" {
    if (-not $NoBuild) {
        # One SCons run for all the targets wanted: it reads the build files and checks the
        # dependency tree once, and builds the independent targets side by side.
        $targets = @()
        if (-not $OnlyChecked) { $targets += @("extension", "tests") }
        if (-not $SkipChecked) { $targets += "tests_checked" }
        Invoke-SCons -Arguments $targets
    }

    Push-Location $root
    try {
        if (-not $OnlyChecked) {
            Write-Host "Running build/sim_tests.exe..."
            $select = @()
            if ($SkipSweep) { $select += "-sfe=$sweep" }
            if ($OnlySweep) { $select += "-sf=$sweep" }
            & (Join-Path $root "build\sim_tests.exe") @select
            if ($LASTEXITCODE -ne 0) { throw "build/sim_tests.exe failed with exit code $LASTEXITCODE" }
        }
        if (-not $SkipChecked) {
            Write-Host "Running build/sim_tests_checked.exe (_GLIBCXX_ASSERTIONS subset)..."
            # Sprint 12 (review section 4): Part 2's society, peoples, motion, land tools, chronicles, trade and saves too.
            & (Join-Path $root "build\sim_tests_checked.exe") "-tc=*grid*,*planet*,*orbit*,*atmosphere*,*aerosol*,*terrain*,*drainage*,*hardship*,*memory*,*undo*,*society*,*peoples*,*motion*,*land*,*chronicles*,*war*,*trade*,*save*"
            if ($LASTEXITCODE -ne 0) { throw "build/sim_tests_checked.exe failed with exit code $LASTEXITCODE" }
        }
    } finally {
        Pop-Location
    }
}

if (-not $SkipGodot -and -not $OnlyChecked) {
    Invoke-Stage "3. Headless Godot extension and play-scene tests" {
        & "$PSScriptRoot\smoke-test.ps1" -NoBuild
        if ($LASTEXITCODE -ne 0) { throw "smoke-test.ps1 failed with exit code $LASTEXITCODE" }
    }
}

if (-not $SkipLauncher -and -not $OnlyChecked) {
    Invoke-Stage "4. Go launcher vet and unit tests" {
        Push-Location (Join-Path $root "tools\launcher")
        try {
            & go vet ./...
            if ($LASTEXITCODE -ne 0) { throw "go vet failed with exit code $LASTEXITCODE" }
            & go test -v ./...
            if ($LASTEXITCODE -ne 0) { throw "go test failed with exit code $LASTEXITCODE" }
        } finally {
            Pop-Location
        }
    }
}

Write-Host ""
Write-Host "All CI checks passed."
