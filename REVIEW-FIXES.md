# Addons Maker Ultimate — Windows development backend patch

This overlay is based on the exact uploaded AppInstallerDesign(1).zip. Back up/commit your project, then copy the files into the corresponding paths. Keep the unchanged original QML, assets, platform code, vcpkg configuration, and packaging scripts. The original `backend/archive.h.bak` is harmless, but **never restore it as `backend/archive.h`**.

## Scope and limits

- Preserves the existing QML signal interface; uses QtConcurrent and QFutureWatcher for background work within the application process. Existing Qt 6.12.1 `/MD` SDK and vcpkg `x64-windows-static-md` remain suitable.
- Windows x64, current-user installation, product-specific constants match `configs/addons-maker.json`. Linux/macOS operations explicitly fail rather than claiming support. Do not run elevated.
- Fresh installs only; existing destinations, pre-existing product registration and conflicting requested shortcuts are rejected. The current default is `Platform::defaultInstallPath(productId)`; the JSON `installation.directory` and shortcut/registration options are not yet runtime configuration. Always creates Start Menu shortcut, uses the wizard's checkbox for desktop shortcut, registers uninstall entry in HKCU. `install-manifest.json` is verified against a hash stored in the registry before uninstall. This is consistency checking, not a cryptographic signature or a security boundary against another process acting as the same user.
- External archive next to setup.exe or embedded `:/payload/application.tar`; no fallback to an external archive if a build configured to embed is missing its resource. Embedded archives are streamed into a temporary file. Extraction validates file contents against the archive manifest, requires the expected executable and `maintenance/uninstall.exe`, and refuses links/overwrite. The current archive format is TAR (ZIP support remains in extractor). Use trusted build outputs; the archive and manifest are not independently authenticated.
- Uninstall preflights tracked files, refuses modified files rather than deleting them, allows missing tracked files for retry, checks registration and manifest identity, removes matching shortcuts, removes verified tracked files, removes only empty tracked directories and unregisters the app. Unknown files, user projects and settings are preserved. A failure during deletion may leave a partial uninstall; close the app and retry. Do not run a second setup concurrently or allow other processes to alter the install tree during operations. Path checks are not a complete defense against concurrent filesystem races.
- **Automatic self-cleanup is deliberately not implemented.** After a successful uninstall, the running `maintenance/uninstall.exe` and `install-manifest.json` remain. Close the uninstaller, then manually remove only those two files and empty folders if desired. The settings checkbox is disabled. If a shortcut cannot be resolved by Qt or was replaced, it is preserved. No `removeRecursively()` on the install directory, no scheduled deletion, no deletion of application settings.
- If registration or shortcut creation fails after extraction commits, the wizard reports failure and the files remain. Do not blindly reinstall over them. If the hash and registry were successfully written, the installed uninstaller can be used for cleanup; otherwise inspect the test installation manually. Do not delete an existing real installation or registry key simply to make this patch work.
- `helper/cleanup.cpp` is still a placeholder, not a build target. The config's schema reference (`configs/app.schema.json`) is missing in the original; not a build blocker. Its branding logo path also doesn't match the actual QML asset; not used by the current runtime. Existing QML branding is unchanged.

## Build in order (x64 Developer PowerShell)

1. Rebuild the **new uninstaller first**. Do not bundle the earlier timer-based executable.

```powershell
.\scripts\build-uninstaller.ps1
```

2. Then stage the Flutter release from H: and compile the external installer. This regenerates the manifest so the hash of the new uninstaller is correct.

```powershell
.\scripts\build-installer.ps1 -VcpkgPath 'C:/Program Files/Microsoft Visual Studio/18/Community/VC/vcpkg'
```

3. If compilation fails after CMake config succeeds, fix the source and resume without repackaging:

```powershell
cmake --build build-installer-x64-windows-static-md-external --parallel 4
```

If you resume manually, copy the `application.tar` from the **actual payload path printed by that same packaging run** next to setup.exe. Do not use a stale archive or the new installer with an old uninstaller.

4. Test in a clean Windows VM or disposable user account. Use Customize to choose a **new** test directory (not an existing app, not the Flutter project or release folder). Verify install, launch, shortcuts and Installed Apps entry. Create an untracked test project in the installed folder, close the Flutter application, then run `maintenance/uninstall.exe` in the test install. Confirm the project is still present, tracked app files are removed, and the remaining manifest and uninstaller are reported honestly. Check failure paths (missing archive, modified payload, existing destination, modified installed file, locked file). Use a VM snapshot before testing. Check dependencies with `dumpbin /dependents` and test clean Windows; `/MD` may require Microsoft VC++ Redistributable even when Qt is static. Flutter has its own runtime requirements.

5. Only after external installer tests pass, build the embedded version:

```powershell
.\scripts\build-installer.ps1 -VcpkgPath 'C:/Program Files/Microsoft Visual Studio/18/Community/VC/vcpkg' -EmbedPayload
```

This is still a **development build**, not a finished production installer. Automatic post-exit cleanup, settings policy, rollback, update/uninstall edge cases, code signing, clean-machine tests and licensing compliance are release work.

## Backend tests

The original tests are a separate CMake project. Added tests for rejecting a missing maintenance executable and an unexpected main executable, and propagated LIBARCHIVE_STATIC for the test target. To run on your existing Qt/vcpkg SDK (test directory is separate):

```powershell
$vp = 'C:/Program Files/Microsoft Visual Studio/18/Community/VC/vcpkg'
cmake -S tests -B build-backend-tests -G Ninja `
    -DCMAKE_BUILD_TYPE=Release `
    -DCMAKE_PREFIX_PATH='C:/Qt/static-msvc-x64' `
    -DCMAKE_TOOLCHAIN_FILE="$vp/scripts/buildsystems/vcpkg.cmake" `
    -DVCPKG_TARGET_TRIPLET=x64-windows-static-md `
    -DVCPKG_MANIFEST_DIR="$((Get-Location).Path)"
cmake --build build-backend-tests --parallel 4
ctest --test-dir build-backend-tests --output-on-failure
```

Tests require Qt Test in your SDK. They exercise parser/extractor only, not full Windows GUI, registry or uninstall operations. The patch was statically reviewed in Linux; Windows/MSVC/Qt 6.12.1 compilation and runtime behavior are unverified. Local CMake validation rejects both targets disabled; no Qt SDK is available here to compile the source or run Qt tests.
