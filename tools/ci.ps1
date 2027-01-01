# Standardized CI test suite for Societas. Runs all verification stages and
# exits non-zero on the first failure:
#   1. Source & repository hygiene (core/bindings boundary, no tracked build outputs, Git LFS payloads)
#   2. C++ build and native simulation tests
#   3. Headless Godot extension smoke test and scripted play-scene flow test
#   4. Go launcher vet and unit tests
#
# Usage:
#   powershell -NoProfile -ExecutionPolicy Bypass -File tools/ci.ps1
#   tools/ci.ps1 [-NoBuild] [-SkipNative] [-SkipGodot] [-SkipLauncher] [-SkipChecked] [-OnlyChecked]
# GitHub runs these stages as separate jobs side by side (.github/workflows/ci.yml),
# calling this script, native-tests.ps1 and smoke-test.ps1. No flags: everything.
param([switch]$NoBuild, [switch]$SkipNative, [switch]$SkipGodot, [switch]$SkipLauncher, [switch]$SkipChecked, [switch]$OnlyChecked)
$ErrorActionPreference = "Stop"
. "$PSScriptRoot\common.ps1"

$root = Get-RepoRoot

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

    # Avoid non-trivially destructible thread_local objects in sim/core and sim/bindings:
    # under MinGW toolchains with emulated TLS (emutls, as on GitHub's Windows runners),
    # winpthreads frees the emutls block before DLL_THREAD_DETACH runs tls_atexit.c,
    # triggering STATUS_HEAP_CORRUPTION (0xC0000374) on thread exit. Use societas::ThreadScratch<T>.
    $simFiles = Get-ChildItem (Join-Path $root "sim\core"), (Join-Path $root "sim\bindings") -Recurse -File -Include *.h,*.hpp,*.c,*.cpp |
        Where-Object { $_.Name -ne "thread_scratch.cpp" }
    $tlsLines = $simFiles | Select-String -Pattern '\bthread_local\b' |
        Where-Object { $_.Line -notmatch '^\s*//' -and $_.Line -notmatch '\bthread_local\s+(const\s+)?(bool|char|int|uint\d+_t|int\d+_t|size_t|float|double|void\s*\*|[\w:]+\s*\*|std::array<)' }
    if ($tlsLines) {
        $tlsLines | ForEach-Object { Write-Host "  FAIL  $($_.Path):$($_.LineNumber): $($_.Line.Trim())" }
        throw "use societas::ThreadScratch<T> instead of non-trivial thread_local in sim/core and sim/bindings"
    }
    Write-Host "  ok    sim/core and sim/bindings have no non-trivial thread_local objects ($($simFiles.Count) files checked)"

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

    # A scroll list built bare shows and hides its bar by rewrapping its own text, which can loop
    # until the game dies (ShellTheme.scroller).
    $bare = $viewFiles | Where-Object { $_.Name -ne "shell_theme.gd" } | Select-String -Pattern 'ScrollContainer\.new\('
    if ($bare) {
        $bare | ForEach-Object { Write-Host "  FAIL  $($_.Path):$($_.LineNumber): $($_.Line.Trim())" }
        throw "build scroll lists with ShellTheme.scroller()"
    }
    Write-Host "  ok    every scroll list keeps room for its bar"

    # Ensure Git LFS binary fixtures and templates are materialized, not pointer stubs.
    $lfsFiles = @()
    $lfsFiles += Get-ChildItem (Join-Path $root "game\assets\templates\*.png") -File
    $lfsFiles += Get-ChildItem (Join-Path $root "sim\tests\data\*.societas") -File
    $lfsFiles += Get-ChildItem (Join-Path $root "game\assets\terrain\*.bin") -File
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
        if (-not $OnlyChecked -and -not $SkipNative) { $targets += @("extension", "tests") }
        if (-not $SkipChecked) { $targets += "tests_checked" }
        Invoke-SCons -Arguments $targets
    }

    Push-Location $root
    try {
        if (-not $OnlyChecked -and -not $SkipNative) {
            Write-Host "Running build/sim_tests.exe in parallel parts..."
            & "$PSScriptRoot\native-tests.ps1"
            if ($LASTEXITCODE -ne 0) { throw "native-tests.ps1 failed with exit code $LASTEXITCODE" }
        }
        if (-not $SkipChecked) {
            Write-Host "Running build/sim_tests_checked.exe (_GLIBCXX_ASSERTIONS subset)..."
            # Sprint 12 (review section 4): Part 2's society, peoples, motion, land tools, chronicles, trade and saves too.
            # Not the preset sweep, which "*planet*" would take in: it runs in full above, and here
            # it was over half of this run.
            & "$PSScriptRoot\native-tests.ps1" -Exe "build\sim_tests_checked.exe" `
                -Include "*grid*,*planet*,*orbit*,*atmosphere*,*aerosol*,*terrain*,*drainage*,*hardship*,*memory*,*undo*,*society*,*peoples*,*motion*,*land*,*chronicles*,*war*,*trade*,*save*,legends:*" `
                -Exclude "every preset combination*" -Stage "checked native tests"
            if ($LASTEXITCODE -ne 0) { throw "the checked native tests failed with exit code $LASTEXITCODE" }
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
