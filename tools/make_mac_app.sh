#!/bin/sh
# Builds the Mac app and puts it into the Applications folder, over the one before (docs/dev/MAC.md).
#   tools/make_mac_app.sh [build folder] [more cmake options]
set -e
here=$(cd "$(dirname "$0")/.." && pwd)
out=${1:-$here/build-mac}
[ $# -gt 0 ] && shift
apps=${TXRD2R_APPS:-/Applications}
name="TXR Drift 2"
command -v cmake > /dev/null || { echo "CMake is missing: https://cmake.org/download or 'brew install cmake'"; exit 1; }
cmake -S "$here" -B "$out" -DCMAKE_BUILD_TYPE=Release "$@"
cmake --build "$out" --target txrd2r_app -j "$(sysctl -n hw.ncpu)"
codesign --verify --strict "$out/$name.app"
if pgrep -x "$name" > /dev/null; then
    echo "The game is running. Quit it, then run this again."
    exit 1
fi
ditto "$out/$name.app" "$apps/$name.app"
codesign --verify --strict "$apps/$name.app"
echo "Installed: $apps/$name.app"
