# Shared helpers for the tools scripts. Dot-source it:  . "$PSScriptRoot\common.ps1"
#
# Get-GodotPath   finds the Godot 4.8 executable (one place for the lookup).
# Invoke-SCons    runs SCons from the repository root with the MinGW flags.

$script:RepoRoot = (Resolve-Path (Join-Path $PSScriptRoot "..")).Path

function Get-RepoRoot { return $script:RepoRoot }

# Finds Godot. Order: the GODOT environment variable, the standard install
# folder, then Godot_v*_console.exe on the PATH. -Windowed returns the
# windowed build next to the console build (for the interactive demo).
function Get-GodotPath {
    param([switch]$Windowed)
    $candidates = @()
    if ($env:GODOT) { $candidates += $env:GODOT }
    $candidates += "C:\Program Files (x86)\Godot\Godot_v4.8-stable_win64_console.exe"
    foreach ($dir in ($env:PATH -split ";")) {
        if ($dir -and (Test-Path $dir)) {
            $found = Get-ChildItem -Path $dir -Filter "Godot_v*_console.exe" -ErrorAction SilentlyContinue | Select-Object -First 1
            if ($found) { $candidates += $found.FullName }
        }
    }
    foreach ($c in $candidates) {
        if (Test-Path $c) {
            $version = & $c --version 2>$null | Select-Object -First 1
            if ($version -notmatch '^(\d+)\.(\d+)' -or [int]$Matches[1] -lt 4 -or ([int]$Matches[1] -eq 4 -and [int]$Matches[2] -lt 8)) { continue }
            if ($Windowed) {
                $win = $c -replace "_console\.exe$", ".exe"
                if (Test-Path $win) { return $win }
            }
            return $c
        }
    }
    throw "Godot 4.8 or newer not found. Set the GODOT environment variable to Godot_v4.8-stable_win64_console.exe."
}

# Finds a way to run SCons: scons on the PATH, else the Python launcher.
function Get-SConsCommand {
    $scons = Get-Command scons -ErrorAction SilentlyContinue
    # The leading comma keeps the one-element array: PowerShell would unroll it
    # to a string, and $cmd[0] would then be the first character of the path.
    if ($scons) { return ,@($scons.Source) }
    foreach ($ver in @("-3.12", "-3.13", "-3")) {
        & py $ver -c "import SCons" 2>$null
        if ($LASTEXITCODE -eq 0) { return @("py", $ver, "-m", "SCons") }
    }
    throw "SCons not found. Install it with: py -m pip install scons"
}

function Ensure-MinGWOnPath {
    if (Get-Command g++ -ErrorAction SilentlyContinue) { return }
    foreach ($dir in @("C:\msys64\ucrt64\bin", "C:\msys64\mingw64\bin", "C:\ProgramData\mingw64\mingw64\bin")) {
        if (Test-Path (Join-Path $dir "g++.exe")) {
            $env:PATH = "$dir;$env:PATH"
            return
        }
    }
}

function Invoke-SCons {
    param([string[]]$Arguments = @())
    Ensure-MinGWOnPath
    $cmd = Get-SConsCommand
    $exe = $cmd[0]
    $rest = @()
    if ($cmd.Length -gt 1) { $rest = $cmd[1..($cmd.Length - 1)] }
    Push-Location $script:RepoRoot
    try {
        & $exe @rest platform=windows use_mingw=yes "-j$([Environment]::ProcessorCount)" @Arguments
        if ($LASTEXITCODE -ne 0) { throw "SCons failed with exit code $LASTEXITCODE" }
    } finally {
        Pop-Location
    }
}
