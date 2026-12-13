#!/bin/bash
set -euo pipefail

root="$(cd "$(dirname "$0")/.." && pwd)"
cd "$root"
qt_bin="${QT_BIN:-$(qmake -query QT_HOST_BINS)}"
mkdir -p build dist
build_dir="$(mktemp -d "$root/build/macos.XXXXXX")"
cd "$build_dir"
"$qt_bin/qmake" "$root/WinUSB.pro" CONFIG+=release "QMAKE_APPLE_DEVICE_ARCHS=arm64 x86_64"
make -j4

app=WinUSB.app
exe="$app/Contents/MacOS/WinUSB"
lipo "$exe" -verify_arch arm64 x86_64
"$qt_bin/macdeployqt" "$app" -codesign=-
codesign --verify --deep --strict "$app"
"$exe" --self-test

# Preserve framework symlinks, file permissions and bundle structure.
archive=WinUSB-macOS-universal.zip
ditto -c -k --keepParent "$app" "$archive"
ditto -x -k "$archive" extracted
codesign --verify --deep --strict "extracted/$app"
"extracted/$exe" --self-test
mv "$archive" "$root/dist/"
cd "$root/dist"
shasum -a 256 "$archive" > "$archive.sha256"
shasum -a 256 -c "$archive.sha256"
