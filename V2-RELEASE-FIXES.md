# RM Installer Framework — v2 release fixes

This is a Windows-first source overlay for the supplied AppInstallerDesign-v2.zip. Back up the project, then extract the patch into its root. Do not delete or regenerate the static Qt SDK. The existing Flutter release is not modified. The patch is not a tested production build: Windows/MSVC, the Qt SDK and PowerShell were unavailable in the review environment.

## Changes

* Repair the invalid `$InstalledSize = ...` statement inside the manifest hashtable; write `installedSizeBytes = $total` instead. Build a matching `payload-info.json` containing installed logical bytes (including the manifest), archive bytes and file count. External mode now needs setup.exe, application.tar AND payload-info.json. Embedded mode embeds both data files with fixed aliases. Do not reuse a payload built by the old uninstaller.
* Customize screen: Browse opens Qt Quick FolderDialog; selecting D:\Applications yields D:\Applications\Addons Maker Ultimate. The text box remains editable. Current scope is per-user only; a fresh writable local directory is required, and existing directories, UNC paths and detected links/junctions are rejected. No Program Files elevation is implemented.
* Storage: display logical installed size, estimated peak required space on destination, available space and estimated remaining space. When archive staging uses a different volume, check that volume separately. Refresh while customizing and check again in the backend. This is an estimate, not a guarantee of actual filesystem allocation or ongoing free space; external metadata is not authenticated. Actual extraction still validates manifest sizes/hashes and checks writes. Register Windows EstimatedSize in KiB from the verified manifest.
* Cleanup: helper/cleanup.cpp now implements post-exit cleanup mode. It copies the verified uninstaller and any manifest-listed app-local CRT DLLs to a unique temporary folder, starts that copy and waits for the original process (PID and creation time). Once the wizard closes, the copy rechecks registration, manifest hash, product identity and remaining tracked files. It deletes only the deferred maintenance files and manifest, then removes empty tracked directories/root. Non-empty/untracked directories and user projects remain. Registry removal is deferred until cleanup finishes. On failure a message and cleanup.log are written. This is not a tiny separate native helper: a temporary copy of the uninstaller, runtime DLLs and log remains in `%TEMP%\RMAddonsMakerCleanup-*` until Windows or the user cleans it. Do not remove those files while cleanup is running. A partial failure after the original executable has been deleted may require manual recovery. There is no full transactional rollback, and filesystem checks are not hardened against concurrent malicious changes. Settings removal stays disabled.
* Runtime: default Qt and libarchive remain static libraries with /MD. The packaging script optionally copies licensed release CRT DLLs from the x64 Microsoft.VC*.CRT redistributable directory to Flutter root and /MD maintenance before hashing. A new optional native /MT bootstrapper bundles the inner embedded setup and those CRT DLLs into one outer PE executable. The bootstrapper extracts its own files to a unique TEMP folder, runs inner setup, waits and removes its known temporary files on normal exit. It adds peak TEMP usage; inner setup separately checks remaining capacity before extracting the app. It does not install a system-wide redistributable or eliminate the inner setup's imports. It does not cover unrelated dependencies, dynamically loaded modules, or all possible CRT/version combinations. Clean-machine tests remain required.

## Build using current static Qt SDK (/MD)

Open x64 Developer PowerShell via devps.cmd. From the project root:

```powershell
.\scripts\build-uninstaller.ps1
```

Find the x64 release CRT redistributable directory supplied by your Visual Studio installation (check REDIST terms). If Developer PowerShell defines VCToolsRedistDir:

```powershell
Get-ChildItem (Join-Path $env:VCToolsRedistDir 'x64') -Directory -Filter 'Microsoft.VC*.CRT'
```

Set $Crt to the actual directory shown (not a System32 path or a DebugCRT directory). Example, if exactly one directory is returned:

```powershell
$Crt = (Get-ChildItem (Join-Path $env:VCToolsRedistDir 'x64') -Directory -Filter 'Microsoft.VC*.CRT' | Select-Object -First 1).FullName
```

Inspect the DLL names/version and ensure architecture is x64 and runtime is compatible with your builds. Build the external test installer:

```powershell
.\scripts\build-installer.ps1 -CrtDirectory $Crt
```

The output is `build-installer-x64-windows-static-md-external/setup.exe` alongside application.tar and payload-info.json. If CRT selection is omitted, the script attempts to discover it; if it cannot, it warns and does not bundle it. For a no-download test using your current SDK, use:

```powershell
.\scripts\build-installer.ps1 -CrtDirectory $Crt -EmbedPayload -BootstrapRuntime
```

The inner embedded setup remains in `build-installer-x64-windows-static-md-embedded/setup.exe`. The distributable outer executable is `dist/AddonsMakerUltimateSetup.exe`. The bootstrapper needs rc.exe, cl.exe and dumpbin from your existing x64 developer environment. A conservative 1500 MiB resource limit is enforced; large payloads may need another packaging method.

To rebuild only the outer launcher using an already-built, **new** embedded setup with a CRT-inclusive payload:

```powershell
.\scripts\build-bootstrapper.ps1 -Setup '.\build-installer-x64-windows-static-md-embedded\setup.exe' -CrtDirectory $Crt
```

Do not use this shortcut with an old payload that lacks the new uninstaller and app-local CRTs.

## Alternative: direct runtime-independent Qt build

If you later build a compatible conventional /MT Qt SDK, use -StaticRuntime with -QtPath for both build scripts and x64-windows-static libarchive. Qt 6.12 also documents a Hybrid CRT static_compiler_runtime feature, which is not interchangeable with conventional /MT. Verify the actual SDK configuration and linker flags before choosing either method. `-RequireStandalone` checks known direct Qt/CRT imports of the uninstaller and setup, requires app-local CRT staging for Flutter, and rejects detected dependency problems. It does not prove runtime independence or cover every indirect dependency. For the direct embedded build, use -EmbedPayload together with -RequireStandalone and the appropriate SDK/runtime flags. The bootstrap route above avoids rebuilding Qt.

## Tests in a disposable Windows VM

1. Build external installer; verify Customize displays sizes, Browse selects a different writable drive, and a missing metadata file or invalid drive blocks installation. Try a fresh destination, not the original release directory.
2. Install to a new folder. Confirm all manifest entries match size/hash; verify Desktop/Start Menu shortcuts, Installed Apps, EstimatedSize, launch.
3. Close the Flutter app; uninstall from maintenance/uninstall.exe. Before clicking Finish, the original maintenance executable may remain. Close the wizard and check that the entire installation directory disappears if there are no untracked entries. Check `%TEMP%\RMAddonsMakerCleanup-*\cleanup.log` for the outcome. Empty untracked directories may remain; they are not deleted blindly.
4. Reinstall to another fresh location, create a test project file inside the install root, uninstall again and check the project file survives. Test modified tracked files and locked files (expected safe failure). Test a second install while the prior uninstall/cleanup is active. Never point the test at real projects.
5. Compile with -EmbedPayload -BootstrapRuntime; run dumpbin /dependents on the outer dist executable (it should not directly import MSVC or Qt DLLs) and on the inner setup (its /MD imports are expected). Test the outer file by itself on a clean, offline Windows VM without the VC++ Redistributable, then launch and uninstall the Flutter app. Review all plugin dependencies separately. Confirm no permanent system runtime installation is needed. Test insufficient TEMP space and crash/failure recovery.
6. Before signing/publishing, review Qt static-linking and Microsoft/third-party redistributable licenses. Sign the installed binaries before hashing; sign inner setup before wrapping if desired, then sign the outer distribution executable last.

## Review verification

The overlay was created from the exact v2 ZIP. CMake's invalid-target guard was exercised successfully; normal configuration stopped at missing Qt development SDK on the review host. No Windows compilation, PowerShell execution or GUI testing was performed. The archive is checked for integrity; tests above are acceptance tests for your machine, not claims of completed testing.
