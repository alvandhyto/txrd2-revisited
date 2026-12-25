#!/bin/sh
# Makes the Xcode project of the iPhone app and opens it (docs/dev/IOS.md).
#   tools/make_ios_project.sh [build folder] [more cmake options]
set -e
here=$(cd "$(dirname "$0")/.." && pwd)
out=${1:-$here/build-ios}
[ $# -gt 0 ] && shift
command -v cmake > /dev/null || { echo "CMake is missing: https://cmake.org/download or 'brew install cmake'"; exit 1; }
xcrun --sdk iphoneos --show-sdk-path > /dev/null 2>&1 || {
    echo "The iPhone SDK is missing. Install Xcode from the App Store, start it once (with iOS chosen), then:"
    echo "  sudo xcode-select -s /Applications/Xcode.app"
    exit 1
}
cmake -S "$here" -B "$out" -G Xcode -DCMAKE_SYSTEM_NAME=iOS -DCMAKE_OSX_ARCHITECTURES=arm64 -DCMAKE_OSX_DEPLOYMENT_TARGET=16.0 "$@"
[ -n "$TXRD2R_NO_OPEN" ] || open "$out/txrd2r.xcodeproj"
