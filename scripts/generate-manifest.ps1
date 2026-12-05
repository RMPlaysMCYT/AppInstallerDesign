<#
.SYNOPSIS
Generates the schemaVersion 1 installation inventory from a staged release.
.PARAMETER Config
Path to the product configuration JSON.
.PARAMETER Staging
Path to the staged application directory, including maintenance/uninstall.exe.
.EXAMPLE
.\scripts\generate-manifest.ps1 -Config .\configs\addons-maker.json -Staging .\staging\addons-maker
#>
[CmdletBinding()]
param(
    [Parameter(Mandatory = $true)][string]$Config,
    [Parameter(Mandatory = $true)][string]$Staging
)
$ErrorActionPreference = 'Stop'
$app = Get-Content -LiteralPath $Config -Raw | ConvertFrom-Json
$root = Get-Item -LiteralPath $Staging -Force
if (!$root.PSIsContainer -or ($root.Attributes -band [IO.FileAttributes]::ReparsePoint)) { throw 'Staging must be a normal directory.' }
$prefix = $root.FullName.TrimEnd('\', '/') + [IO.Path]::DirectorySeparatorChar
foreach ($field in @('productId', 'productName', 'publisher', 'version')) {
    if ([string]::IsNullOrWhiteSpace([string]$app.$field)) { throw "Missing configuration field: $field" }
}
if ($app.productId -notmatch '^[A-Za-z0-9][A-Za-z0-9._-]{0,127}$') { throw 'Invalid productId.' }
$exe = ([string]$app.build.executable).Replace('\', '/')
function Assert-RelativePath([string]$path) {
    if (!$path -or $path.Length -gt 4096) { throw "Invalid relative path: $path" }
    foreach ($part in $path.Split('/')) {
        if (!$part -or $part -eq '.' -or $part -eq '..' -or $part -match '[\x00-\x1f\x7f<>:"\\|?*]' -or $part -match '[. ]$' -or $part -match '^(CON|PRN|AUX|NUL|COM[1-9\u00b9\u00b2\u00b3]|LPT[1-9\u00b9\u00b2\u00b3])(?:\.|$)') { throw "Unsafe manifest path: $path" }
    }
}
Assert-RelativePath $exe
Assert-RelativePath ([string]$app.productId)
$pending = New-Object 'System.Collections.Generic.Stack[System.IO.DirectoryInfo]'
$pending.Push($root)
$seen = New-Object 'System.Collections.Generic.HashSet[string]' ([StringComparer]::OrdinalIgnoreCase)
$files = New-Object 'System.Collections.Generic.List[object]'
$hasExe = $false
$total = [long]0
$entryCount = 0
while ($pending.Count -gt 0) {
    $dir = $pending.Pop()
    foreach ($item in Get-ChildItem -LiteralPath $dir.FullName -Force) {
        if ($item.Attributes -band [IO.FileAttributes]::ReparsePoint) { throw "Links/junctions are unsupported: $($item.FullName)" }
        $rel = $item.FullName.Substring($prefix.Length).Replace('\', '/')
        Assert-RelativePath $rel
        if (!$seen.Add($rel.Normalize())) { throw "Duplicate path: $rel" }
        if ($rel -ieq 'install-manifest.json') {
            if ($item.PSIsContainer -or $rel -cne 'install-manifest.json') { throw 'Invalid reserved manifest path.' }
            continue
        }
        $entryCount++
        if ($entryCount -gt 100000) { throw 'Too many archive entries.' }
        if ($item.PSIsContainer) { $pending.Push($item); continue }
        $total += $item.Length
        if ($total -gt 8GB) { throw 'Payload exceeds extractor size limit.' }
        if ($rel -ceq $exe) { $hasExe = $true }
        $files.Add([ordered]@{
                path   = $rel
                size   = [long]$item.Length
                sha256 = (Get-FileHash -LiteralPath $item.FullName -Algorithm SHA256).Hash.ToLowerInvariant()
            })
    }
}
if (!$hasExe) { throw "Configured executable not found in staging: $exe" }
$manifest = [ordered]@{
    schemaVersion  = 1
    productId      = $app.productId
    productName    = $app.productName
    publisher      = $app.publisher
    version        = $app.version
    executable     = $exe
    installation   = $app.installation
    uninstallation = $app.uninstallation
    files          = @($files.ToArray() | Sort-Object { $_.path })
    installedSizeBytes = $total
}
$json = $manifest | ConvertTo-Json -Depth 20
$encoding = New-Object System.Text.UTF8Encoding($false)
$bytes = $encoding.GetByteCount($json)
if ($bytes -gt 64MB -or ($total + $bytes) -gt 8GB) { throw 'Manifest or total payload exceeds extractor size limit.' }
$output = Join-Path $root.FullName 'install-manifest.json'
[IO.File]::WriteAllText($output, $json, $encoding)
Write-Host "Manifest generated: $output ($($files.Count) files)"
