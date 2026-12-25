#!/bin/bash
set -eu
cd "$(dirname "$0")/../.."
if [[ ! -f web/mark.svg ]]; then
    echo "Для сборки приложения нужен файл web/mark.svg из модуля диспетчерской." >&2
    exit 1
fi
temp="$(mktemp -d)"
trap 'rm -rf -- "$temp"' EXIT
app="$temp/Вектор.app"
mkdir -p "$app/Contents/MacOS" "$app/Contents/Resources"
cp scripts/mac/Info.plist "$app/Contents/"
clang -fobjc-arc -framework Cocoa scripts/mac/Icon.m -o "$temp/icon"
"$temp/icon" web/mark.svg "$app/Contents/Resources/Vector.icns"
clang -O2 -fobjc-arc -arch x86_64 -arch arm64 -mmacosx-version-min=12.0 -framework Cocoa scripts/mac/Launcher.m -o "$temp/Vector"
cp "$temp/Vector" "$app/Contents/MacOS/Vector"
codesign --force --sign - "$app"
codesign --verify --strict "$app"
mkdir -p Вектор.app/Contents
cp -R "$app/Contents/." Вектор.app/Contents/
codesign --verify Вектор.app
