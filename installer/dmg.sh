#!/usr/bin/env bash
set -euo pipefail

output=$1
mount="$RUNNER_TEMP/installer"

# Wheels and bundled frameworks can require a newer OS than FFmpeg.
app="build/installer/dist/SH1DSi Installer.app"
find "$app" -type f -exec file {} + | awk -F ': ' '/Mach-O/ {print $1}' |
  while IFS= read -r binary; do
    otool -arch "$(uname -m)" -l "$binary" | awk -v file="$binary" '
      $1 == "cmd" { legacy = ($2 == "LC_VERSION_MIN_MACOSX") }
      $1 == "minos" || (legacy && $1 == "version") { print $2, file }'
  done > build/deployment.txt
test -s build/deployment.txt
sort -rn build/deployment.txt | sed -n '1,10p'

mkdir build/dmg
cp -R "$app" build/dmg/
hdiutil create -volname "SH1DSi Installer" -srcfolder build/dmg -format UDZO "$output"
hdiutil attach -readonly -nobrowse -mountpoint "$mount" "$output"
trap 'hdiutil detach "$mount"' EXIT
"$mount/SH1DSi Installer.app/Contents/MacOS/SH1DSi Installer" --check
