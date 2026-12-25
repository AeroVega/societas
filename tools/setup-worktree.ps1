# Prepares a new git worktree: copies the compiled godot-cpp and simulation
# objects from the main checkout, so that the first build compiles only what
# differs. Without them it compiles godot-cpp from scratch, about 9 minutes.
#   tools/setup-worktree.ps1     then build as usual (tools/build.ps1)
# T3 Code runs it when it creates a worktree. Safe to run again: a worktree that
# already has a build record copies nothing. SCons compares the contents of every
# source, so objects of files that differ here are compiled again.
$ErrorActionPreference = "Stop"
. "$PSScriptRoot\common.ps1"

$root = Get-RepoRoot
$record = ".sconsign.dblite"  # SCons's record of what each object was built from

function Invoke-Git {
    $out = & git @args
    if ($LASTEXITCODE -ne 0) { throw "git $($args -join ' ') failed with exit code $LASTEXITCODE" }
    return $out
}

# What to copy: folder, file pattern. godot-cpp's generated sources hold their objects too.
$parts = @(
    @("extern\godot-cpp\gen", "*"),
    @("extern\godot-cpp\bin", "*"),
    @("extern\godot-cpp\src", "*.o"),
    @("sim", "*.o")
)

# Names, sizes and times of the main checkout's build, to notice a build running during the copy.
function Get-BuildState([string]$From) {
    $files = @(Get-Item -LiteralPath (Join-Path $From $record) -Force)
    foreach ($part in $parts) { $files += Get-ChildItem -LiteralPath (Join-Path $From $part[0]) -Recurse -File -Filter $part[1] }
    return ($files | ForEach-Object { "$($_.FullName)|$($_.Length)|$($_.LastWriteTimeUtc.Ticks)" }) -join "`n"
}

# Returns why nothing was copied, or "" after a copy.
function Copy-MainBuild {
    if (Test-Path -LiteralPath (Join-Path $root $record)) { return "this checkout already has a build record" }
    $common = Invoke-Git -C $root rev-parse --path-format=absolute --git-common-dir
    $main = (Resolve-Path (Split-Path $common -Parent)).Path
    if ($main -eq $root) { return "this is the main checkout" }
    foreach ($need in @($record, "extern\godot-cpp\gen", "extern\godot-cpp\bin")) {
        if (-not (Test-Path -LiteralPath (Join-Path $main $need))) { return "the main checkout ($main) has no complete build: run tools/build.ps1 there" }
    }
    $here = Invoke-Git -C "$root\extern\godot-cpp" rev-parse HEAD
    $there = Invoke-Git -C "$main\extern\godot-cpp" rev-parse HEAD
    if ($here -ne $there) { return "the main checkout has another godot-cpp commit ($there, here $here)" }

    $before = Get-BuildState $main
    foreach ($part in $parts) {
        robocopy (Join-Path $main $part[0]) (Join-Path $root $part[0]) $part[1] /S /MT:8 /R:1 /W:1 /NFL /NDL /NJH /NJS /NP | Out-Null
        if ($LASTEXITCODE -ge 8) { throw "copying $($part[0]) failed (robocopy $LASTEXITCODE)" }
    }
    # The record goes last: without it SCons trusts none of the objects, so a
    # copy that stops half-way, or that met a running build, only costs time.
    $temp = Join-Path $root "$record.copy"
    Copy-Item -LiteralPath (Join-Path $main $record) -Destination $temp -Force
    if ((Get-BuildState $main) -ne $before) {
        Remove-Item -LiteralPath $temp -Force
        return "the main checkout was building during the copy: run this again when it is done"
    }
    Move-Item -LiteralPath $temp -Destination (Join-Path $root $record)
    return ""
}

$clock = [System.Diagnostics.Stopwatch]::StartNew()
if (-not (Test-Path "$root\extern\godot-cpp\SConstruct")) { Invoke-Git -C $root submodule update --init --recursive | Out-Null }
$why = Copy-MainBuild
if ($why) { Write-Host "Copied no build: $why." }
else { Write-Host ("Copied the main checkout's build in {0:n0} s." -f $clock.Elapsed.TotalSeconds) }

exit 0
