# RM Installer Framework — Windows x64 packaging scripts

Copy the files into your existing AppInstallerDesign project, preserving the folders. Back up your current CMakeLists.txt, scripts and config first. Merge vcpkg.json if you already have other dependencies. The configuration is based on the earlier uploaded project; review the app version and executable filename before use. The default runtime choice is /MD to match the previously observed static Qt SDK. Use -StaticRuntime with BOTH scripts only if your SDK was built with compatible conventional /MT linkage.

## 1. Prepare your developer shell

Use your x64 devps.cmd. CMake 3.24+ is required by these scripts for --fresh. Ninja, tar.exe and PowerShell 5.1+ are required. For installer builds, vcpkg must be bootstrapped at C:/vcpkg (or pass -VcpkgPath).

Check `backend/archive.h`. In your uploaded ZIP it is empty (CRLF only); remove that obsolete local header if it is still empty, because it shadows `<archive.h>`. Keep `backend/archive.cpp` and `backend/payloadarchive.h`. The included CMakeLists.txt is based on your previously reviewed version, with a warning and a LIBARCHIVE_STATIC definition for the two known static vcpkg triplets. If you have more recent CMake changes, merge instead of overwriting.

## 2. Build uninstaller (skip if already built)

```powershell
.\scripts\build-uninstaller.ps1
```

Expected: `build-uninstaller-static/uninstall.exe`. This script does not make the uninstaller's C++ removal implementation functional. Verify standalone runtime dependencies before bundling it. If you used a different build folder, specify `-Uninstaller` below.

## 3. Prepare payload without compiling

```powershell
.\scripts\build-installer.ps1 -PrepareOnly
```

The existing release at H:/Projects/addons_maker_desktop/build/windows/x64/runner/Release is copied into a unique staging directory. It is not rebuilt or modified. The uninstaller is copied into maintenance/, then the manifest is generated and the archive is created with root-level names (no ./ prefix). The script prints the actual staging and payload paths. Old staging/payload directories are left intact intentionally. The script checks file paths, rejects reparse points inside the enumerated tree, and checks expected executable and size limits. It is intended for trusted, quiescent build outputs, not adversarial concurrent filesystem changes.

If using another release folder:

```powershell
.\scripts\build-installer.ps1 -PrepareOnly -ReleasePath 'H:\Projects\addons_maker_desktop\build\windows\x64\runner\Release' -Uninstaller '.\build-uninstaller-static\uninstall.exe'
```

Run the manifest generator alone against an existing staging directory with:

```powershell
.\scripts\generate-manifest.ps1 -Config '.\configs\addons-maker.json' -Staging '<actual staging directory>'
```

Do not generate it in your live Flutter source or install directory. Do not change staged files after hashing them.

## 4. Build a development installer (external TAR)

```powershell
.\scripts\build-installer.ps1
```

Output: `build-installer-x64-windows-static-md-external/setup.exe` and `application.tar`. The command prepares a fresh staging directory and archive each time. Your C++ backend must implement loading the archive alongside setup.exe.

## 5. Build the embedded installer

After implementing and testing real installation/uninstallation, run:

```powershell
.\scripts\build-installer.ps1 -EmbedPayload
```

Output: `build-installer-x64-windows-static-md-embedded/setup.exe`. The CMake file embeds the unique archive path with the runtime alias `:/payload/application.tar`. Use `-QtPath`, `-VcpkgPath`, and `-Jobs` if your paths or build settings differ.

## Known source issues (not replaced by this bundle)

- The earlier separately uploaded installer.cpp contains duplicate definitions of Installer::defaultInstallPath(). The ZIP version contains just one, so check your current file. Keep only the Platform::defaultInstallPath version if duplicated.
- Ensure main_installer.cpp exposes installerBackend and main_uninstaller.cpp exposes uninstallerBackend before engine.loadFromModule(). The ZIP versions already do so. Keep your existing successful static QML plugin imports.
- The uploaded ZIP installer.cpp returns an explicit "Installation engine is not implemented yet" failure. It must load/copy the archive and call PayloadArchive::installVerified on a worker thread, then register shortcuts and uninstaller. This is not implemented here.
- The earlier uninstaller.cpp uses a timer, not file removal. Do not publish it. Implement manifest-driven deletion, preserve projects, handle settings only when requested, remove registration/shortcuts, and arrange post-exit removal of the running executable. The cleanup.cpp placeholder is not compiled.
- The extractor accepts only a new destination whose parent exists; a real backend must prepare a safe parent and reject unsupported upgrades. It does not yet support all normal installer scenarios.
- A single installer file can still depend on the MSVC redistributable with /MD. Check dumpbin and clean Windows execution; Flutter's own DLLs are normal installed files. Comply with Qt and dependency license requirements before distributing.

## Validation limitations

Scripts were reviewed against the uploaded config, manifest parser, filesystem path checks and archive extractor. JSON and ZIP structure and the TAR naming approach were checked in the Linux environment. PowerShell, Qt SDK, MSVC and the H: drive are not available here, so the scripts and Windows compilation were not executed end-to-end. Run -PrepareOnly first. These are packaging/build changes, not a finished installation engine.
