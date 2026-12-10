<#
.SYNOPSIS
Build a native /MT single-file launcher containing the embedded Qt setup and licensed x64 CRT DLLs.
.DESCRIPTION
Run in x64 Developer PowerShell. The inner setup must already contain application.tar and payload-info.json.
The launcher extracts its private copies to TEMP, runs setup and removes those copies after exit.
#>
[CmdletBinding()]
param(
    [Parameter(Mandatory=$true)][string]$Setup,
    [Parameter(Mandatory=$true)][string]$CrtDirectory,
    [string]$Output
)
$ErrorActionPreference = 'Stop'
$root = Split-Path $PSScriptRoot -Parent
$Setup = (Resolve-Path -LiteralPath $Setup).Path
if (!$Output) { $Output = Join-Path $root 'dist/AddonsMakerUltimateSetup.exe' }
$Output = [IO.Path]::GetFullPath($Output)
if ($Output -ieq $Setup) { throw 'Output must not overwrite the inner setup.' }
$crt = @(Get-ChildItem -LiteralPath $CrtDirectory -File | Where-Object { $_.Name -match '^(msvcp140(?:_[0-9]+|_atomic_wait|_codecvt_ids)?|vcruntime140(?:_[0-9]+|_threads)?|concrt140|vccorlib140|vcomp140)\.dll$' })
if (!(($crt.Name -contains 'msvcp140.dll') -and ($crt.Name -contains 'vcruntime140.dll'))) { throw 'Provide the licensed x64 Microsoft.VC*.CRT directory from Visual Studio.' }
$imports = & dumpbin /dependents $Setup | Out-String
if ($LASTEXITCODE -ne 0) { throw 'Cannot inspect inner Setup.' }
if ($imports -match '(?im)^\s*(Qt6[^\s]*|archive|libcrypto[^\s]*)\.dll\s*$') { throw 'Inner setup must already link Qt/libarchive statically.' }
foreach ($line in ($imports -split '\r?\n')) {
    $dll = $line.Trim()
    if ($dll -match '^(msvcp140[^\s]*|vcruntime140[^\s]*|concrt140|vccorlib140|vcomp140)\.dll$' -and $crt.Name -notcontains $dll) { throw "Missing runtime dependency: $dll" }
}
$build = Join-Path $root ('build-bootstrap-' + [guid]::NewGuid().ToString('N').Substring(0,12))
New-Item -ItemType Directory -Path $build,(Split-Path $Output -Parent) -Force | Out-Null
Copy-Item -LiteralPath $Setup -Destination (Join-Path $build 'setup.exe')
foreach ($dll in $crt) { Copy-Item -LiteralPath $dll.FullName -Destination $build }
$names = @('setup.exe') + @($crt.Name)
# PE/RC/linker practical limits: use split packages for very large installers.
$total = [long](($names | ForEach-Object { (Get-Item -LiteralPath (Join-Path $build $_)).Length } | Measure-Object -Sum).Sum)
if ($total -gt 1500MB) { throw 'Bootstrap resource exceeds conservative 1500 MiB limit; use a compatible static runtime or split distribution.' }
$rc = @(); $header = @('static const ResourceEntry bootstrapFiles[] = {'); $id = 100
foreach ($name in $names) {
    $rc += ('{0} RCDATA "{1}"' -f $id,$name)
    $header += ('    {{ {0}, L"{1}" }},' -f $id,$name)
    $id++
}
$header += '};'
# Use the same product icon on the outer, user-facing executable.
$InstallerIcon = Join-Path $root 'Installer.ico'
if (!(Test-Path -LiteralPath $InstallerIcon -PathType Leaf)) {
    throw "Missing installer icon: $InstallerIcon. Run image_conv.py first."
}
Copy-Item -LiteralPath $InstallerIcon -Destination (Join-Path $build 'Installer.ico') -Force
# Icon group ID 1 is separate from the RCDATA payload IDs (100+).
$rc += '1 ICON "Installer.ico"'
$rc | Set-Content -LiteralPath (Join-Path $build 'bootstrap.rc') -Encoding ASCII
$header | Set-Content -LiteralPath (Join-Path $build 'bootstrap-files.h') -Encoding ASCII
Push-Location $build
try {
    & rc.exe /nologo /fo bootstrap.res bootstrap.rc
    if ($LASTEXITCODE -ne 0) { throw 'Resource compilation failed.' }
    & cl.exe /nologo /std:c++17 /EHsc /O2 /MT /utf-8 /DUNICODE /D_UNICODE "/I$build" (Join-Path $root 'helper/bootstrap.cpp') bootstrap.res "/Fe:$Output" /link /SUBSYSTEM:WINDOWS /MACHINE:X64 user32.lib ole32.lib
    if ($LASTEXITCODE -ne 0) { throw 'Bootstrap compilation failed.' }
} finally { Pop-Location }
$dependencies = & dumpbin /dependents $Output | Out-String
if ($LASTEXITCODE -ne 0 -or $dependencies -match '(?im)^\s*(msvcp140[^\s]*|vcruntime140[^\s]*|concrt140|vccorlib140|vcomp140|Qt6[^\s]*)\.dll\s*$') { throw 'Bootstrap still has a non-system runtime import; inspect it before release.' }
Write-Host "Single-file launcher: $Output"
Write-Warning 'Test on clean Windows. The bootstrap adds temporary extraction space and is not a substitute for dependency testing or licensing review.'
