#!/usr/bin/env bash
# Development preview: compile and deploy the Qt wizard with the portable Flutter artifact.
set -euo pipefail
if [[ $# != 2 || $(uname -s) != Linux ]]; then
  echo 'Usage on Linux: build-installer-linux.sh FLUTTER_TAR_GZ NEW_STAGE_DIRECTORY' >&2; exit 2
fi
root=$(cd -- "$(dirname -- "$0")/.." && pwd -P)
qt=${QT_ROOT_DIR:?Set QT_ROOT_DIR to the Qt 6.8 desktop SDK}
archive=$1; stage=$2
[[ -s "$archive" && ! -e "$stage" && ! -L "$stage" && $(uname -m) == x86_64 ]]
[[ -d "$qt/lib" && -d "$qt/plugins" && -d "$qt/qml" ]]
tar -tzf "$archive" >/dev/null
build=$(mktemp -d "${TMPDIR:-/tmp}/rm-linux-build.XXXXXX")
trap 'rm -rf -- "$build"' EXIT
cmake -S "$root" -B "$build" -G Ninja -DCMAKE_BUILD_TYPE=Release \
  "-DCMAKE_PREFIX_PATH=$qt" -DBUILD_INSTALLER=ON -DBUILD_UNINSTALLER=ON -DEMBED_PAYLOAD=OFF
cmake --build "$build" --parallel "${RM_BUILD_JOBS:-2}" --target setup uninstall
[[ -x "$build/setup" && -x "$build/uninstall" ]]
mkdir -p -- "$(dirname -- "$stage")"
mkdir -- "$stage"
stage=$(cd -- "$stage" && pwd -P)
mkdir -- "$stage/bin" "$stage/lib" "$stage/portable"
install -m 755 "$build/setup" "$build/uninstall" "$stage/bin/"
# Broad Qt SDK runtime copy for development only. Preserve SONAME symlinks.
shopt -s nullglob
libs=("$qt"/lib/*.so*)
(( ${#libs[@]} > 0 ))
cp -a -- "${libs[@]}" "$stage/lib/"
cp -a -- "$qt/plugins" "$qt/qml" "$stage/"
# Keep Qt runtime paths relative to the deployed executable.
cat > "$stage/bin/qt.conf" <<'CONF'
[Paths]
Prefix=..
Libraries=lib
Plugins=plugins
QmlImports=qml
CONF
cp -- "$archive" "$stage/portable/AddonsMakerUltimate-Linux-x64-portable.tar.gz"
cat > "$stage/launch-preview.sh" <<'LAUNCH'
#!/usr/bin/env bash
set -euo pipefail
root=$(cd -- "$(dirname -- "$0")" && pwd -P)
case "${1:-setup}" in setup|uninstall) target=${1:-setup} ;; *) echo 'Use setup or uninstall' >&2; exit 2 ;; esac
export LD_LIBRARY_PATH="$root/lib"
export QT_PLUGIN_PATH="$root/plugins"
export QML_IMPORT_PATH="$root/qml"
export QML2_IMPORT_PATH="$root/qml"
# Use the bundled XCB plugin (X11 or XWayland required).
export QT_QPA_PLATFORM=xcb
printf '%s\n' 'DEVELOPMENT PREVIEW: Linux install/uninstall is not implemented.' >&2
exec "$root/bin/$target"
LAUNCH
chmod 755 "$stage/launch-preview.sh"
cat > "$stage/README-PREVIEW.txt" <<'NOTICE'
DEVELOPMENT PREVIEW — NOT A FUNCTIONAL INSTALLER
The Qt executables are UI and runtime compilation previews. Linux installation and uninstallation are not implemented.
No verified native installer payload is embedded. Do not use the wizards to install/remove files.
The original Flutter application archive is in portable/. Extract it separately to test the application.
Build baseline: Ubuntu 24.04 x86_64. Qt libraries are bundled; host glibc, libarchive, X11/XWayland, OpenGL and other system libraries are still required.
This is not an AppImage or a universal Linux binary. Review dependency licenses before any distribution.
NOTICE
# Validate primary binaries and XCB platform plugin against the packaged Qt runtime.
[[ -f "$stage/plugins/platforms/libqxcb.so" ]]
for f in "$stage/bin/setup" "$stage/bin/uninstall" "$stage/plugins/platforms/libqxcb.so"; do
  dependencies=$(LD_LIBRARY_PATH="$stage/lib" ldd "$f")
  printf '%s\n' "$dependencies"
  if grep -q 'not found' <<< "$dependencies"; then echo "Unresolved dependency: $f" >&2; exit 1; fi
  if grep -E '=> .*libQt6' <<< "$dependencies" | grep -Fv "$(cd "$stage/lib" && pwd -P)/"; then
    echo "Qt dependency resolved outside packaged runtime: $f" >&2; exit 1
  fi
done
