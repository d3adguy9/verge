#!/bin/bash
set -euo pipefail

if [[ "$(uname -s)" != Darwin || "$(uname -m)" != arm64 ]]; then
    printf '%s\n' 'This build requires a native Apple Silicon macOS shell.' >&2
    exit 1
fi

if ! xcode-select -p >/dev/null 2>&1 || ! xcrun --sdk macosx --find clang >/dev/null 2>&1; then
    printf '%s\n' 'Install Xcode or the Command Line Tools, then run this script again.' >&2
    exit 1
fi

root="$(cd "$(dirname "$0")/.." && pwd)"
output="$root/dist"
scratch="$(mktemp -d /tmp/verge-m4.XXXXXXXX)"
trap 'rm -rf -- "$scratch"' EXIT

fetch() {
    local url="$1" sha="$2" dest="$3"
    /usr/bin/curl --fail --location --silent --show-error --retry 2 -o "$dest" "$url"
    printf '%s  %s\n' "$sha" "$dest" | /usr/bin/shasum -a 256 -c -
}

if command -v cmake >/dev/null 2>&1; then
    cmake=cmake
else
    version=3.31.8
    cmake_name="cmake-$version-macos-universal"
    fetch "https://github.com/Kitware/CMake/releases/download/v$version/$cmake_name.tar.gz" \
        d1449f969c54d5c00886d5b643340d493dfb3c81cb39ee29b35453395c11ebf7 "$scratch/CMake.tar.gz"
    /usr/bin/tar -xzf "$scratch/CMake.tar.gz" -C "$scratch"
    cmake="$scratch/$cmake_name/CMake.app/Contents/bin/cmake"
fi

fetch "https://codeload.github.com/juce-framework/JUCE/zip/refs/tags/8.0.8" \
    69cbe15fc43c258cfe5e1c7475d5f476dec7565b22793b03e241bd4d5ba61c46 "$scratch/JUCE.zip"
/usr/bin/ditto -x -k "$scratch/JUCE.zip" "$scratch"

build="$scratch/build"
"$cmake" -S "$root" -B "$build" -G "Unix Makefiles" \
    -DCMAKE_BUILD_TYPE=Release \
    -DCMAKE_OSX_ARCHITECTURES=arm64 \
    -DCMAKE_OSX_DEPLOYMENT_TARGET=13.0 \
    -DCMAKE_OSX_SYSROOT="$(xcrun --sdk macosx --show-sdk-path)" \
    "-DJUCE_DIR=$scratch/JUCE-8.0.8"
"$cmake" --build "$build" --config Release --target Verge_VST3 --parallel 3

bundle="$build/Verge_artefacts/Release/VST3/VERGE.vst3"
plist="$bundle/Contents/Info.plist"
/usr/bin/plutil -lint "$plist"
executable="$(/usr/libexec/PlistBuddy -c 'Print :CFBundleExecutable' "$plist")"
binary="$bundle/Contents/MacOS/$executable"
if [[ "$(/usr/bin/lipo -archs "$binary")" != arm64 ]]; then
    printf '%s\n' 'Unexpected plug-in architecture.' >&2
    exit 1
fi
symbols="$(/usr/bin/nm -gU "$binary")"
if ! grep -Eq '[[:space:]]_GetPluginFactory$' <<<"$symbols"; then
    printf '%s\n' 'Missing VST3 factory entry point.' >&2
    exit 1
fi
if [[ ! -s "$bundle/Contents/Resources/moduleinfo.json" ]]; then
    printf '%s\n' 'JUCE did not generate the VST3 module manifest.' >&2
    exit 1
fi

mkdir -p "$bundle/Contents/Resources"
cp "$root/Position-Credits.txt" "$bundle/Contents/Resources/Position-Credits.txt"
cp "$root/fonts/OFL.txt" "$bundle/Contents/Resources/Barlow-OFL.txt"
/usr/bin/codesign --force --sign - "$bundle"
/usr/bin/codesign --verify --strict --verbose=2 "$bundle"

# Keep the bundle's executable permission and directory structure in the ZIP.
mkdir -p "$output"
archive="VERGE-0.4.0-macos-arm64.zip"
/usr/bin/ditto -c -k --sequesterRsrc --keepParent "$bundle" "$scratch/$archive"
mv -f "$scratch/$archive" "$output/$archive"
printf 'Ready to share: %s\n' "$output/$archive"
