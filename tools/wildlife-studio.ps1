# Photographs the ordinary animals with the game's own shader, lit and in black silhouette (tools/wildlife_studio.gd).
#   tools/wildlife-studio.ps1 [-Only cragbuck,greatox] [-Out build/wildlife-studio] [-Lod 0] [-Pose walk:0.25] [-Far 2] [-View head]
# -Far 2 stands twice as far off, for a pose that leaves the frame, such as a hop. -View head shows the head alone, from the side, ahead and close to the eye.
param([string]$Only = "", [string]$Out = "build/wildlife-studio", [int]$Lod = 0, [string]$Pose = "idle:0.0", [double]$Far = 1.0, [ValidateSet("whole", "head")][string]$View = "whole", [int]$TimeoutMinutes = 5, [switch]$NoGpuLock)
$ErrorActionPreference = "Stop"
. "$PSScriptRoot\common.ps1"
$root = Get-RepoRoot
$outDir = [System.IO.Path]::GetFullPath([System.IO.Path]::Combine($root, $Out))
New-Item -ItemType Directory -Force $outDir | Out-Null
$arguments = @("--path", "`"$(Join-Path $root 'game')`"", "--script", "`"$(Join-Path $PSScriptRoot 'wildlife_studio.gd')`"", "--resolution", "800x600",
    "--", "`"--out=$($outDir -replace '\\', '/')`"", "--lod=$Lod", "--pose=$Pose", "--far=$($Far.ToString([cultureinfo]::InvariantCulture))", "--view=$View")
if ($Only) { $arguments += "--only=$($Only -replace '\s', '')" }
$log = Join-Path $outDir "studio.log"
$exitCode = Invoke-WithGpuLock -Label "wildlife-studio" -NoLock:$NoGpuLock -Body {
    $p = Start-Process -FilePath (Get-GodotPath) -PassThru -NoNewWindow -ArgumentList $arguments -RedirectStandardOutput $log -RedirectStandardError "$log.err"
    $null = $p.Handle      # keeps the exit code readable
    $end = (Get-Date).AddMinutes($TimeoutMinutes)
    while (-not $p.WaitForExit(500)) {
        $broken = Select-String -Path "$log.err" -Pattern "SCRIPT ERROR|SHADER ERROR" | Select-Object -First 1
        if ($broken -or (Get-Date) -gt $end) {
            $p.Kill()
            if ($broken) { Get-Content "$log.err" | Select-Object -First 12 | Write-Host }
            throw $(if ($broken) { "The studio stopped: $($broken.Line)" } else { "No result in $TimeoutMinutes minutes" })
        }
    }
    $p.ExitCode
}
Select-String -Path $log -Pattern "^STUDIO" | ForEach-Object { $_.Line }
exit $exitCode
