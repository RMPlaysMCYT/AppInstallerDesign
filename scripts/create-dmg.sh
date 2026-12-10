#!/usr/bin/env bash
set -euo pipefail
if [[ $# != 2 || $(uname -s) != Darwin ]]; then
  echo 'Usage on macOS: create-dmg.sh STAGE NEW_OUTPUT.dmg' >&2; exit 2
fi
stage=$1; output=$2
[[ "$output" == *.dmg && ! -e "$output" && ! -L "$output" ]]
[[ -d "$stage/RM Setup Preview.app" && -d "$stage/RM Uninstall Preview.app" ]]
[[ -s "$stage/README-PREVIEW.txt" && -s "$stage/portable/AddonsMakerUltimate-macOS-app.zip" ]]
mkdir -p -- "$(dirname -- "$output")"
hdiutil create -srcfolder "$stage" -volname 'AMU Setup Preview' -format UDZO "$output"
hdiutil verify "$output"
[[ -s "$output" ]]
