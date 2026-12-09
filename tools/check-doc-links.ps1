# Checks the relative links and #anchors in the project's Markdown files
# (everything except extern/, build/ and .godot/). Run by tools/ci.ps1.
# Web links are not fetched. Throws after listing every broken link.
param([string]$Root = (Resolve-Path (Join-Path $PSScriptRoot "..")).Path)
$ErrorActionPreference = "Stop"

# GitHub's heading anchor: lower case, markup removed, punctuation removed, spaces to hyphens.
function ConvertTo-Anchor([string]$heading) {
    $s = $heading.Trim().ToLowerInvariant() -replace '[*`_]', ''
    $s = $s -replace '[^\w\- ]', ''
    return ($s -replace ' ', '-')
}

$files = Get-ChildItem -Path $Root -Recurse -Filter *.md -File |
    Where-Object { $_.FullName -notmatch '[\\/](extern|build|\.godot|\.git)[\\/]' }

$anchors = @{}
foreach ($f in $files) {
    $text = Get-Content -LiteralPath $f.FullName -Raw -Encoding UTF8
    $set = @{}
    foreach ($m in [regex]::Matches($text, '(?m)^#{1,6}\s+(.*)$')) {
        $set[(ConvertTo-Anchor $m.Groups[1].Value)] = $true
    }
    $anchors[$f.FullName] = $set
}

$linkPattern = '\[[^\]]*\]\(([^)\s]+)(?:\s+"[^"]*")?\)'
$problems = @()
foreach ($f in $files) {
    $text = Get-Content -LiteralPath $f.FullName -Raw -Encoding UTF8
    $rel = $f.FullName.Substring($Root.Length).TrimStart('\', '/')
    foreach ($m in [regex]::Matches($text, $linkPattern)) {
        $target = $m.Groups[1].Value
        if ($target -match '^[a-zA-Z][a-zA-Z0-9+.-]*:') { continue }   # http:, https:, mailto:
        $path, $frag = $target -split '#', 2
        $path = [uri]::UnescapeDataString($path)
        if ($path -eq '') {
            $targetFile = $f.FullName
        } else {
            $targetFile = [System.IO.Path]::GetFullPath((Join-Path $f.DirectoryName $path))
        }
        if (-not (Test-Path -LiteralPath $targetFile)) {
            $problems += "  FAIL  ${rel}: missing target '$target'"
            continue
        }
        $known = $anchors[$targetFile]
        if ($frag -and $targetFile.EndsWith('.md') -and -not ($known -and $known.ContainsKey($frag.ToLowerInvariant()))) {
            $problems += "  FAIL  ${rel}: no heading for anchor '$target'"
        }
    }
}

if ($problems.Count -gt 0) {
    $problems | ForEach-Object { Write-Host $_ }
    throw "$($problems.Count) broken link(s) in the Markdown documentation"
}
Write-Host "  ok    relative links and anchors resolve in $($files.Count) Markdown files"
