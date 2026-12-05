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
    [string]$CrtDirectory,
    [switch]$RequireStandalone,
    [switch]$BootstrapRuntime,
    [switch]$PrepareOnly,
    [switch]$EmbedPayload,
    [ValidateRange(1,64)][int]$Jobs = 4
)
$ErrorActionPreference = 'Stop'
if ($BootstrapRuntime -and (!$EmbedPayload -or $RequireStandalone)) { throw '-BootstrapRuntime requires -EmbedPayload and is an alternative to -RequireStandalone.' }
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
# App-local CRT for Flutter and (if /MD) the maintenance executable.
# Only use files from the licensed Visual Studio redistributable directory.
if (!$CrtDirectory -and $env:VCToolsRedistDir) {
    $crt = @(Get-ChildItem -LiteralPath (Join-Path $env:VCToolsRedistDir 'x64') -Directory -Filter 'Microsoft.VC*.CRT' -ErrorAction SilentlyContinue)
    if ($crt.Count -eq 1) { $CrtDirectory = $crt[0].FullName }
}
if ($CrtDirectory) {
    $crtFiles = @(Get-ChildItem -LiteralPath $CrtDirectory -File | Where-Object { $_.Name -match '^(msvcp140(?:_[0-9]+|_atomic_wait|_codecvt_ids)?|vcruntime140(?:_[0-9]+|_threads)?|concrt140|vccorlib140|vcomp140)\.dll$' })
    if (!(($crtFiles.Name -contains 'msvcp140.dll') -and ($crtFiles.Name -contains 'vcruntime140.dll'))) { throw 'Select the x64 Microsoft.VC*.CRT redistributable directory, not System32.' }
    foreach ($dll in $crtFiles) {
        Copy-Item -LiteralPath $dll.FullName -Destination $stage -Force
        if (!$StaticRuntime) { Copy-Item -LiteralPath $dll.FullName -Destination $maintenance -Force }
    }
} else { Write-Warning 'No CRT directory detected. Flutter and /MD maintenance may need the VC++ Redistributable. Pass -CrtDirectory to stage licensed x64 DLLs.' }
if ($BootstrapRuntime -and !$CrtDirectory) { throw 'For -BootstrapRuntime, provide -CrtDirectory (licensed x64 CRT DLLs).' }
if ($BootstrapRuntime -or $RequireStandalone) {
    # Check directly imported CRT DLL names in staged binaries. This does not
    # prove dynamically loaded plugins or non-CRT dependencies are available.
    foreach ($binary in Get-ChildItem -LiteralPath $stage -Recurse -File | Where-Object { $_.Extension -in @('.exe','.dll') }) {
        $imports = & dumpbin /dependents $binary.FullName | Out-String
        if ($LASTEXITCODE -ne 0) { throw "Cannot inspect staged PE: $($binary.FullName)" }
        foreach ($line in ($imports -split '\r?\n')) {
            $name = $line.Trim()
            if ($name -match '^(msvcp140[^\s]*|vcruntime140[^\s]*|concrt140|vccorlib140|vcomp140)\.dll$') {
                $appLocal = Join-Path $stage $name
                if ($binary.FullName.StartsWith($maintenance + [IO.Path]::DirectorySeparatorChar, [StringComparison]::OrdinalIgnoreCase)) { $appLocal = Join-Path $maintenance $name }
                if (!(Test-Path -LiteralPath $appLocal -PathType Leaf)) { throw "Missing app-local CRT $name required by $($binary.Name). Review the appropriate licensed redistributable directory." }
            }
        }
    }
}
if ($RequireStandalone) {
    if (!$CrtDirectory) { throw 'For a standalone release, provide -CrtDirectory for the Flutter payload.' }
    $imports = & dumpbin /dependents $Uninstaller | Out-String
    if ($LASTEXITCODE -ne 0 -or $imports -match '(?im)^\s*(msvcp140[^\s]*|vcruntime140[^\s]*|concrt140|vccorlib140|vcomp140|Qt6[^\s]*)\.dll\s*$') { throw 'Uninstaller still imports Qt or MSVC DLLs; choose a compatible runtime-independent SDK/build.' }
}
& (Join-Path $PSScriptRoot 'generate-manifest.ps1') -Config $Config -Staging $stage
$payload = Join-Path $payloadDir 'application.tar'
$names = @(Get-ChildItem -LiteralPath $stage -Force | ForEach-Object { $_.Name })
# Archive the actual names, not '.', which the strict extractor rejects.
& tar.exe -cf $payload -C $stage -- @names
if ($LASTEXITCODE -ne 0) { throw 'TAR creation failed.' }
& tar.exe -tf $payload | Out-Null
if ($LASTEXITCODE -ne 0) { throw 'TAR listing failed.' }
$inventory = Get-Content -LiteralPath (Join-Path $stage 'install-manifest.json') -Raw | ConvertFrom-Json
$info = [ordered]@{
    schemaVersion = 1
    installedBytes = [long]$inventory.installedSizeBytes + (Get-Item -LiteralPath (Join-Path $stage 'install-manifest.json')).Length
    archiveBytes = (Get-Item -LiteralPath $payload).Length
    fileCount = @($inventory.files).Count + 1
}
$infoFile = Join-Path $payloadDir 'payload-info.json'
[IO.File]::WriteAllText($infoFile, ($info | ConvertTo-Json), (New-Object System.Text.UTF8Encoding($false)))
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
if ($EmbedPayload) { $cmakeArgs += @("-DPAYLOAD_FILE=$payload", "-DPAYLOAD_INFO_FILE=$infoFile") }
& cmake @cmakeArgs
if ($LASTEXITCODE -ne 0) { throw 'Installer configuration failed.' }
& cmake --build $build --parallel $Jobs
if ($LASTEXITCODE -ne 0) { throw 'Installer compilation failed.' }
$setup = Join-Path $build 'setup.exe'
if (!(Test-Path -LiteralPath $setup -PathType Leaf)) { throw "Missing output: $setup" }
if (!$EmbedPayload) {
    Copy-Item -LiteralPath $payload -Destination (Join-Path $build 'application.tar') -Force
    Copy-Item -LiteralPath $infoFile -Destination (Join-Path $build 'payload-info.json') -Force
}
if ($RequireStandalone) {
    $imports = & dumpbin /dependents $setup | Out-String
    if ($LASTEXITCODE -ne 0 -or $imports -match '(?im)^\s*(msvcp140[^\s]*|vcruntime140[^\s]*|concrt140|vccorlib140|vcomp140|Qt6[^\s]*)\.dll\s*$') { throw 'Setup still imports Qt or MSVC DLLs. Do not distribute as runtime-independent.' }
}
if ($BootstrapRuntime) {
    & (Join-Path $PSScriptRoot 'build-bootstrapper.ps1') -Setup $setup -CrtDirectory $CrtDirectory
}
Write-Host "Installer build output: $setup"
Write-Warning 'Compilation is not proof of real install/uninstall behavior. Do not publish before testing the backend and runtime dependencies.'
