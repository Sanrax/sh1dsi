#!/usr/bin/env bash
set -euo pipefail

out="$PWD/build/ffmpeg"
exe=ffmpeg
flags=()
while IFS= read -r flag; do
    flags+=("${flag%$'\r'}")
done < installer/ffmpeg.flags
if [[ ${MSYSTEM:-} == MINGW64 ]]; then
    exe=ffmpeg.exe
    flags+=(--extra-ldflags=-static)
fi

if [[ ! -f "$out/$exe" || ! -f "$out/COPYING.LGPLv2.1" ]]; then
    mkdir -p "$out"
    work=$(mktemp -d)
    trap 'rm -rf "$work"' EXIT
    cd "$work"
    curl --fail --location --retry 3 -o source.tar.xz \
        "https://ffmpeg.org/releases/ffmpeg-${FFMPEG_VERSION}.tar.xz"
    if command -v sha256sum >/dev/null; then
        echo "$FFMPEG_SHA256  source.tar.xz" | sha256sum -c -
    else
        echo "$FFMPEG_SHA256  source.tar.xz" | shasum -a 256 -c -
    fi
    tar -xf source.tar.xz
    cd "ffmpeg-$FFMPEG_VERSION"
    ./configure "${flags[@]}"
    make -j4 "$exe"
    cp "$exe" COPYING.LGPLv2.1 "$out"
fi

cd "$out"
chmod +x "$exe"
version=$(./"$exe" -version)
echo "$version"
if grep -Eq -- '--enable-(gpl|nonfree)' <<<"$version"; then
    echo "Refusing to package a GPL or nonfree FFmpeg build" >&2
    exit 1
fi
grep -Fq "ffmpeg version $FFMPEG_VERSION " <<<"$version"
./"$exe" -hide_banner -demuxers | grep -w psxstr
if [[ $exe == ffmpeg.exe ]]; then
    imports=$(objdump -p "$exe" | grep 'DLL Name')
    echo "$imports"
    if grep -Eiq 'lib(gcc|stdc\+\+|winpthread|ssp)|msys-' <<<"$imports"; then
        exit 1
    fi
fi
