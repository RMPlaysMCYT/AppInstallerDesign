#!/usr/bin/env bash
# Development preview: compile the Qt wizard, not a working installation engine.
set -euo pipefail
if [[ $# != 2 || $(uname -s) != Darwin ]]; then
  echo 'Usage on macOS: build-installer-macos.sh FLUTTER_ZIP NEW_STAGE_DIRECTORY' >&2; exit 2
fi
root=$(cd -- "$(dirname -- "$0")/.." && pwd -P)
qt=${QT_ROOT_DIR:?Set QT_ROOT_DIR to the Qt 6.8 desktop SDK}
archive=$1; stage=$2
[[ -s "$archive" && ! -e "$stage" && ! -L "$stage" ]]
[[ -x "$qt/bin/macdeployqt" && $(uname -m) == arm64 ]]
unzip -tq "$archive"
# Prefer the Apple SDK's system libarchive when headers and linker stub exist.
# Fall back to the Homebrew SDK used by framework-ci.yml.
sdk=$(xcrun --sdk macosx --show-sdk-path)
if [[ -f "$sdk/usr/include/archive.h" && -f "$sdk/usr/lib/libarchive.tbd" ]]; then
  archive_include="$sdk/usr/include"
  archive_lib="$sdk/usr/lib/libarchive.tbd"
else
  brew_archive=$(brew --prefix libarchive)
  archive_include="$brew_archive/include"
  archive_lib="$brew_archive/lib/libarchive.dylib"
fi
[[ -f "$archive_include/archive.h" && -f "$archive_lib" ]]
build=$(mktemp -d "${TMPDIR:-/tmp}/rm-macos-build.XXXXXX")
trap 'rm -rf -- "$build"' EXIT
cmake -S "$root" -B "$build" -G Ninja \
  -DCMAKE_BUILD_TYPE=Release "-DCMAKE_PREFIX_PATH=$qt" \
  "-DCMAKE_OSX_SYSROOT=$sdk" -DCMAKE_OSX_ARCHITECTURES=arm64 \
  "-DLibArchive_INCLUDE_DIR=$archive_include" "-DLibArchive_LIBRARY=$archive_lib" \
  -DBUILD_INSTALLER=ON -DBUILD_UNINSTALLER=ON -DEMBED_PAYLOAD=OFF
cmake --build "$build" --parallel "${RM_BUILD_JOBS:-2}" --target setup uninstall
mkdir -p -- "$(dirname -- "$stage")"
mkdir -- "$stage"
for target in setup uninstall; do
  app="$build/$target.app"
  [[ -d "$app" && -x "$app/Contents/MacOS/$target" ]]
  # Include source QML and generated local QML module metadata in import scanning.
  "$qt/bin/macdeployqt" "$app" "-qmldir=$root/AppInstallerDesignContent" \
    "-qmlimport=$build/qml" -appstore-compliant -verbose=2
  # These optional database drivers require external vendor libraries and
  # are not needed by the current installer. Keep SQLite and other plugins.
  for plugin in libqsqlmimer.dylib libqsqlodbc.dylib libqsqlpsql.dylib; do
    rm -f -- "$app/Contents/PlugIns/sqldrivers/$plugin"
  done
  binary="$app/Contents/MacOS/$target"
  lipo -archs "$binary"
  lipo "$binary" -verify_arch arm64
  [[ -d "$app/Contents/Frameworks" ]]
  [[ -f "$app/Contents/PlugIns/platforms/libqcocoa.dylib" ]]
  # Catch absolute build-machine dylib references. Relative dyld paths still need a clean-Mac launch test.
  # Snapshot the file list before validation.
  # Prevent find from continuing after temporary-directory cleanup.
  file_list="$build/${target}-mach-o-files.list"

  find "$app/Contents" -type f -print0 > "$file_list"

  echo "Validating Mach-O dependencies for $target"

  while IFS= read -r -d '' binary; do

    if ! file -b "$binary" | grep -q 'Mach-O'; then
      continue
    fi

    # Read actual dynamic-library load commands.
    # LC_ID_DYLIB is intentionally excluded because it is
    # the library's own identification name.
    dependencies=$(
      otool -arch arm64 -l "$binary" | awk '
        $1 == "cmd" {
          is_dependency = ($2 ~ /^LC_(LOAD|LOAD_WEAK|REEXPORT|LOAD_UPWARD|LAZY_LOAD)_DYLIB$/)
        }

        is_dependency && $1 == "name" {
          sub(/^[[:space:]]*name[[:space:]]+/, "")
          sub(/[[:space:]]+\(offset [0-9]+\)$/, "")
          print
          is_dependency = 0
        }
      '
    )

    while IFS= read -r dep; do
      case "$dep" in
        ''|@rpath/*|@loader_path/*|@executable_path/*)
          ;;

        /usr/lib/*|/System/Library/*)
          ;;

        /*)
          echo "Non-system absolute dependency:" >&2
          echo "Binary: $binary" >&2
          echo "Dependency: $dep" >&2
          exit 1
          ;;
      esac
    done <<< "$dependencies"

  done < "$file_list"

  echo "Mach-O dependency validation passed for $target"
  # Local ad-hoc signature only; not Developer ID or notarization.
  codesign --force --deep --sign - "$app"
  codesign --verify --deep --strict "$app"
  if [[ "$target" == setup ]]; then name='RM Setup Preview.app'; else name='RM Uninstall Preview.app'; fi
  ditto "$app" "$stage/$name"
done
mkdir -- "$stage/portable"
cp -- "$archive" "$stage/portable/AddonsMakerUltimate-macOS-app.zip"
cat > "$stage/README-PREVIEW.txt" <<'NOTICE'
DEVELOPMENT PREVIEW — NOT A FUNCTIONAL INSTALLER
The Qt setup/uninstall applications are UI and runtime compilation previews.
The current C++ backend supports installation on Windows only.
No verified native installer payload is embedded. Do not use these wizards to install/remove files.
The original Flutter application ZIP is in portable/; extract it separately to test the app.
ARM64 Qt preview; locally ad-hoc signed, not Developer ID signed or notarized.
Do not publish to users. Test on a clean Mac and review Qt/dependency licensing first.
NOTICE
