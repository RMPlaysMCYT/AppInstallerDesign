<#
.SYNOPSIS
Builds the standalone Qt uninstaller in a separate CMake build directory.
#>
[CmdletBinding()]
param(
    [string]$QtPath = 'C:/Qt/static-msvc-x64',
    [switch]$StaticRuntime,
    [ValidateRange(1,64)][int]$Jobs = 4
)
$ErrorActionPreference = 'Stop'
$root = Split-Path $PSScriptRoot -Parent
$runtime = if ($StaticRuntime) { 'ON' } else { 'OFF' }
$build = Join-Path $root $(if ($StaticRuntime) { 'build-uninstaller-static-mt' } else { 'build-uninstaller-static' })
if (!(Test-Path -LiteralPath (Join-Path $QtPath 'lib/cmake/Qt6/Qt6Config.cmake'))) { throw "Qt SDK not found: $QtPath" }
& cmake --fresh -S $root -B $build -G Ninja '-DCMAKE_BUILD_TYPE=Release' "-DCMAKE_PREFIX_PATH=$QtPath" "-DUSE_STATIC_RUNTIME=$runtime" '-DBUILD_INSTALLER=OFF' '-DBUILD_UNINSTALLER=ON' '-DEMBED_PAYLOAD=OFF' '-DVCPKG_MANIFEST_MODE=OFF'
if ($LASTEXITCODE -ne 0) { throw 'Uninstaller configuration failed.' }
& cmake --build $build --parallel $Jobs
if ($LASTEXITCODE -ne 0) { throw 'Uninstaller compilation failed.' }
$exe = Join-Path $build 'uninstall.exe'
if (!(Test-Path -LiteralPath $exe -PathType Leaf)) { throw "Missing output: $exe" }
Write-Host "Uninstaller: $exe"
