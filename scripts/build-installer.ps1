<#
.SYNOPSIS
Stages an existing Windows release, bundles its uninstaller, generates a manifest,
creates a compatible TAR and optionally compiles setup.exe.
.PARAMETER PrepareOnly
Create staging and payload only, without running CMake.
.PARAMETER EmbedPayload
Embed the archive in setup.exe rather than copy it alongside the executable.
#>
[CmdletBinding()]
param(
    [string]$Config,
    [string]$ReleasePath,
    [string]$Uninstaller,
    [string]$QtPath = 'C:/Qt/static-msvc-x64',
    [string]$VcpkgPath = 'C:/Program Files/Microsoft Visual Studio/18/Community/VC/vcpkg',
    [switch]$StaticRuntime,
    [switch]$PrepareOnly,
    [switch]$EmbedPayload,
    [ValidateRange(1,64)][int]$Jobs = 4
)
$ErrorActionPreference = 'Stop'
$root = Split-Path $PSScriptRoot -Parent
if (!$Config) { $Config = Join-Path $root 'configs/addons-maker.json' }
$Config = (Resolve-Path -LiteralPath $Config).Path
$app = Get-Content -LiteralPath $Config -Raw | ConvertFrom-Json
if ($app.platform -ne 'windows' -or $app.architecture -ne 'x64') { throw 'This packaging script targets Windows x64.' }
if ($app.productId -notmatch '^[A-Za-z0-9][A-Za-z0-9._-]{0,127}$' -or $app.productId -match '[. ]$') { throw 'Invalid productId.' }
if (!$ReleasePath) { $ReleasePath = Join-Path $app.build.projectPath $app.build.outputPath }
if (!$Uninstaller) {
    $folder = if ($StaticRuntime) { 'build-uninstaller-static-mt' } else { 'build-uninstaller-static' }
    $Uninstaller = Join-Path $root "$folder/uninstall.exe"
}
$release = Get-Item -LiteralPath $ReleasePath -Force
if (!$release.PSIsContainer) { throw 'Release path is not a directory.' }
$Uninstaller = (Resolve-Path -LiteralPath $Uninstaller).Path
if (!(Test-Path -LiteralPath $Uninstaller -PathType Leaf)) { throw 'Uninstaller must be a file.' }
# Refuse symlinks/junctions before copying anything.
$pending = New-Object 'System.Collections.Generic.Stack[System.IO.DirectoryInfo]'
$pending.Push($release)
while ($pending.Count -gt 0) {
    $dir = $pending.Pop()
    if ($dir.Attributes -band [IO.FileAttributes]::ReparsePoint) { throw "Release contains a link: $($dir.FullName)" }
    foreach ($item in Get-ChildItem -LiteralPath $dir.FullName -Force) {
        if ($item.Attributes -band [IO.FileAttributes]::ReparsePoint) { throw "Release contains a link: $($item.FullName)" }
        if ($item.PSIsContainer) { $pending.Push($item) }
    }
}
if ((Get-Item -LiteralPath $Uninstaller -Force).Attributes -band [IO.FileAttributes]::ReparsePoint) { throw 'Uninstaller must not be a link.' }
if ((Test-Path -LiteralPath (Join-Path $release.FullName 'maintenance')) -or (Test-Path -LiteralPath (Join-Path $release.FullName 'install-manifest.json'))) { throw 'Use a clean Flutter release without maintenance or install-manifest.json.' }
$tag = "$($app.productId)-$([Guid]::NewGuid().ToString('N').Substring(0,12))"
$stage = Join-Path $root "staging/$tag"
$payloadDir = Join-Path $root "payload/$tag"
New-Item -ItemType Directory -Path $stage,$payloadDir -Force | Out-Null
foreach ($item in Get-ChildItem -LiteralPath $release.FullName -Force) {
    Copy-Item -LiteralPath $item.FullName -Destination $stage -Recurse -Force
}
$maintenance = Join-Path $stage 'maintenance'
New-Item -ItemType Directory -Path $maintenance | Out-Null
Copy-Item -LiteralPath $Uninstaller -Destination (Join-Path $maintenance 'uninstall.exe')
& (Join-Path $PSScriptRoot 'generate-manifest.ps1') -Config $Config -Staging $stage
$payload = Join-Path $payloadDir 'application.tar'
$names = @(Get-ChildItem -LiteralPath $stage -Force | ForEach-Object { $_.Name })
# Archive the actual names, not '.', which the strict extractor rejects.
& tar.exe -cf $payload -C $stage -- @names
if ($LASTEXITCODE -ne 0) { throw 'TAR creation failed.' }
& tar.exe -tf $payload | Out-Null
if ($LASTEXITCODE -ne 0) { throw 'TAR listing failed.' }
Write-Host "Staging: $stage"
Write-Host "Payload: $payload"
if ($PrepareOnly) { return }
$toolchain = Join-Path $VcpkgPath 'scripts/buildsystems/vcpkg.cmake'
if (!(Test-Path -LiteralPath $toolchain -PathType Leaf)) { throw "vcpkg toolchain not found: $toolchain" }
if (!(Test-Path -LiteralPath (Join-Path $root 'vcpkg.json') -PathType Leaf)) { throw 'Missing vcpkg.json in Qt project root.' }
if (!(Test-Path -LiteralPath (Join-Path $QtPath 'lib/cmake/Qt6/Qt6Config.cmake'))) { throw "Qt SDK not found: $QtPath" }
$runtime = if ($StaticRuntime) { 'ON' } else { 'OFF' }
$triplet = if ($StaticRuntime) { 'x64-windows-static' } else { 'x64-windows-static-md' }
$mode = if ($EmbedPayload) { 'embedded' } else { 'external' }
$embed = if ($EmbedPayload) { 'ON' } else { 'OFF' }
$build = Join-Path $root "build-installer-$triplet-$mode"
$cmakeArgs = @('--fresh','-S',$root,'-B',$build,'-G','Ninja','-DCMAKE_BUILD_TYPE=Release',"-DCMAKE_PREFIX_PATH=$QtPath","-DCMAKE_TOOLCHAIN_FILE=$toolchain","-DVCPKG_TARGET_TRIPLET=$triplet",'-DVCPKG_MANIFEST_MODE=ON',"-DUSE_STATIC_RUNTIME=$runtime",'-DBUILD_INSTALLER=ON','-DBUILD_UNINSTALLER=OFF',"-DEMBED_PAYLOAD=$embed")
if ($EmbedPayload) { $cmakeArgs += "-DPAYLOAD_FILE=$payload" }
& cmake @cmakeArgs
if ($LASTEXITCODE -ne 0) { throw 'Installer configuration failed.' }
& cmake --build $build --parallel $Jobs
if ($LASTEXITCODE -ne 0) { throw 'Installer compilation failed.' }
$setup = Join-Path $build 'setup.exe'
if (!(Test-Path -LiteralPath $setup -PathType Leaf)) { throw "Missing output: $setup" }
if (!$EmbedPayload) { Copy-Item -LiteralPath $payload -Destination (Join-Path $build 'application.tar') -Force }
Write-Host "Installer build output: $setup"
Write-Warning 'Compilation is not proof of real install/uninstall behavior. Do not publish before testing the backend and runtime dependencies.'
