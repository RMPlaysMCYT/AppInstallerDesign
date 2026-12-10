#!/usr/bin/env bash
set -euo pipefail
if [[ $# != 2 || $(uname -s) != Linux ]]; then
  echo 'Usage on Linux: create-run.sh STAGE NEW_OUTPUT.run' >&2; exit 2
fi
stage=$1; output=$2
[[ "$output" == *.run && ! -e "$output" && ! -L "$output" ]]
[[ -x "$stage/launch-preview.sh" && -x "$stage/bin/setup" && -x "$stage/bin/uninstall" ]]
[[ -s "$stage/README-PREVIEW.txt" && -s "$stage/portable/AddonsMakerUltimate-Linux-x64-portable.tar.gz" ]]
mkdir -p -- "$(dirname -- "$output")"
# No elevation, no persistent installation, no automatic extraction to system folders.
makeself --gzip --nox11 --nochown "$stage" "$output" 'AMU Setup Development Preview' ./launch-preview.sh
chmod 755 "$output"
# Verify the archive, without running the Qt preview.
bash "$output" --check
[[ -s "$output" ]]
