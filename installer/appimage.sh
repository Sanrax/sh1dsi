#!/usr/bin/env bash
set -euo pipefail
output="$PWD/$1"
export ARCH
ARCH=$(uname -m)
case "$ARCH" in
    x86_64)
        tool=e8c1169c4af66c3184d7ee110713d4be04befe671fa358e2c1591ee840553b03
        runtime=617aa77314d57c8b8e4fae9c3f0b35af7b30d5529cb69e98f64f92510ed98a46 ;;
    aarch64)
        tool=d6a061996de690434996c2a523eafedd0a23780aaf02d69ce364537e71607e94
        runtime=9a72a744d221576c9347ec074243acc5c3c7568896b12714e0e82e9f0bf47900 ;;
    *) exit 1 ;;
esac
cd build/installer
id=io.github.sanrax.sh1dsi
mkdir -p AppDir/usr/share/{applications,metainfo}
cp ../../installer/sh1dsi.appdata.xml "AppDir/usr/share/metainfo/$id.appdata.xml"
cp -a dist/sh1dsi-installer AppDir/usr/bin
cp ../../assets/launcher-icon.png AppDir/sh1dsi.png
cat >AppDir/AppRun <<'EOF'
#!/bin/sh
exec "$APPDIR/usr/bin/sh1dsi-installer" "$@"
EOF
cat >"AppDir/$id.desktop" <<'EOF'
[Desktop Entry]
Type=Application
Name=SH1DSi Installer
Exec=sh1dsi-installer
Icon=sh1dsi
Categories=Utility;
Terminal=false
EOF
cp "AppDir/$id.desktop" AppDir/usr/share/applications/
curl -fsSL --retry 3 "https://github.com/AppImage/appimagetool/releases/download/continuous/appimagetool-$ARCH.AppImage" -o appimagetool
curl -fsSL --retry 3 "https://github.com/AppImage/type2-runtime/releases/download/continuous/runtime-$ARCH" -o runtime
echo "$tool  appimagetool" | sha256sum -c -
echo "$runtime  runtime" | sha256sum -c -
chmod +x appimagetool AppDir/AppRun
./appimagetool --appimage-extract-and-run --runtime-file runtime AppDir "$output"
xvfb-run -a "$output" --appimage-extract-and-run --check
