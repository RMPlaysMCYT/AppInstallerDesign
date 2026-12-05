param(
    [string]$QtPath = "C:/Qt/6.12.1/msvc2022_64"
)

$ErrorActionPreference = "Stop"

$Root = Split-Path $PSScriptRoot -Parent

$Build = Join-Path $Root "build-uninstaller-x64"
$Dist = Join-Path $Root "dist/uninstaller"
$Qml = Join-Path $Root "AppInstallerDesignContent"

$env:PATH = "$QtPath/bin;$env:PATH"

# Configure CMake

Write-Host "Configuring uninstaller..." -ForegroundColor Cyan

cmake -S $Root -B $Build `
    -G Ninja `
    -DCMAKE_BUILD_TYPE=Release `
    "-DCMAKE_PREFIX_PATH=$QtPath" `
    -DBUILD_INSTALLER=OFF `
    -DBUILD_UNINSTALLER=ON

if ($LASTEXITCODE -ne 0) {
    throw "CMake configuration failed."
}

# Compile

Write-Host "Building uninstaller..." -ForegroundColor Cyan

cmake --build $Build --parallel

if ($LASTEXITCODE -ne 0) {
    throw "Uninstaller compilation failed."
}

# Prepare deployment directory

New-Item -ItemType Directory `
    -Path $Dist -Force | Out-Null

Copy-Item `
    "$Build/uninstall.exe" `
    "$Dist/uninstall.exe" -Force

# Deploy Qt runtime

Write-Host "Deploying Qt runtime..." -ForegroundColor Cyan

& "$QtPath/bin/windeployqt.exe" `
    --release `
    --qmldir $Qml `
    "$Dist/uninstall.exe"

if ($LASTEXITCODE -ne 0) {
    throw "Qt deployment failed."
}

Write-Host ""
Write-Host "Uninstaller build completed!" -ForegroundColor Green
Write-Host "Output: $Dist"