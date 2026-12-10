# RM Installer Framework — icon integration patch

Based on `AppInstallerDesign (2).zip`. Extract this patch into the root of your existing project, after backing up your source files. Do not extract into a nested folder.

## Changes

- `main_installer.cpp`: absent from the latest archive; restored from `AppInstallerDesign-v2.zip`, with the installer window icon added. Preserves `installerBackend`, both static QML plugin imports, and the `App` QML module entry point.
- `main_uninstaller.cpp`: adds the Qt window icon after QGuiApplication creation, preserving the `--rm-cleanup` QCoreApplication branch.
- `CMakeLists.txt`: keeps the already-present `rm_embed_icon()` calls and generated RC resources; corrects the stale `extrait.py` error message. The existing root `Installer.rc` and `Uninstaller.rc` are not used by this method and do not need to be added to targets. Do not attach both manual and generated RC resources.
- `scripts/build-bootstrapper.ps1`: adds the icon resource to the outer single-file launcher without changing its RCDATA payload entries.
- `image_conv.py`: improves the missing-Pillow hint for uv environments. The script already resolves images relative to itself and verifies icon sizes.
- `Installer.ico` and `Uninstaller.ico`: generated from your supplied 2000 × 2000 RGB PNGs; each contains 16, 24, 32, 48, 64, 128 and 256 px frames. The original PNG files are unchanged and are required in the project root.

## Build instructions (Windows x64, existing /MD static Qt SDK)

Open your x64 Visual Studio Developer PowerShell in the project root. Check `cl.exe`, `rc.exe`, `cmake`, `ninja` and `dumpbin` are available. If your trusted local PowerShell scripts are blocked, use `Set-ExecutionPolicy -Scope Process -ExecutionPolicy Bypass` for this session only.

The ICO files are already generated. You do not need Python to compile this patch. If you later change the PNGs, regenerate using:

```powershell
uv run --no-project --python 3.12 --with Pillow .\image_conv.py
```

Build the uninstaller first:

```powershell
.\scripts\build-uninstaller.ps1
```

The final packaging step needs your licensed x64 Visual Studio redistributable directory. Inspect the available directories:

```powershell
Get-ChildItem (Join-Path $env:VCToolsRedistDir 'x64') -Directory -Filter 'Microsoft.VC*.CRT'
```

Set `$Crt` to the appropriate x64 release CRT directory shown above (not a debug or System32 directory). Then:

```powershell
$VcpkgRoot = 'C:/Program Files/Microsoft Visual Studio/18/Community/VC/vcpkg'
.\scripts\build-installer.ps1 -VcpkgPath $VcpkgRoot -CrtDirectory $Crt -EmbedPayload -BootstrapRuntime
```

The script uses the existing `configs/addons-maker.json` application release path, bundles the rebuilt uninstaller and regenerates the manifest. If the Flutter release is elsewhere, pass `-ReleasePath` with its actual directory. Expected final file: `dist/AddonsMakerUltimateSetup.exe`.

## Verification

- Check `build-uninstaller-static/uninstall.exe` and the embedded `setup.exe` in File Explorer.
- Check the outer `dist/AddonsMakerUltimateSetup.exe` as well: it has its own PE icon.
- Test window/taskbar icons, installation and uninstallation in a disposable directory or VM. Explorer may cache icons; try a new filename to inspect the new executable.
- Do not rebuild the static Qt SDK or delete `C:/Qt/build-static` just for these changes.

## Scope and tests

The source archive has no ICO files and no installer entry point; they are supplied in this patch. The existing CMake branding function was already implemented. Icon conversion was run against the actual supplied PNG images, and all seven sizes in each ICO were verified. Windows MSVC, Qt SDK and PowerShell were not available for an actual compile/run here. This is a Windows icon integration patch, not a Linux/macOS port or an audit of the entire install/uninstall backend. No changes were made to application payload, cleanup logic, or signing.
