#!/bin/bash
# Build Italosynth on a Mac with no network.
#
# Usage:  ./build_mac_offline.sh [vst3sdk folder] [cmake executable]
#
# Defaults: SDK in ~/Developer/vst3sdk, cmake found in PATH.
# Example with the CMake tarball unpacked on the Desktop:
#   ./build_mac_offline.sh ~/Developer/vst3sdk ~/Desktop/cmake-*/CMake.app/Contents/bin/cmake
#
# What it does:
#   1. configures the plugin with the GUI on, for Apple Silicon
#   2. builds the VST3 bundle
#   3. copies the bundle into ~/Library/Audio/Plug-Ins/VST3/
# No network is used at any step.

set -e

SCRIPT_DIR="$(cd "$(dirname "$0")" && pwd)"
PLUGIN_DIR="$SCRIPT_DIR/../plugin"
SDK="${1:-$HOME/Developer/vst3sdk}"
CMAKE="${2:-cmake}"
BUILD="${BUILD_DIR:-$HOME/Developer/build-italosynth}"

if [ ! -d "$SDK/public.sdk" ]; then
    echo "No VST3 SDK in $SDK"
    echo "Usage: $0 [vst3sdk folder] [cmake executable]"
    exit 1
fi

if ! command -v "$CMAKE" > /dev/null 2>&1 && [ ! -x "$CMAKE" ]; then
    echo "No cmake at $CMAKE"
    exit 1
fi

echo "SDK:   $SDK"
echo "CMake: $CMAKE"
echo "Build: $BUILD"

"$CMAKE" -S "$PLUGIN_DIR" -B "$BUILD" \
    -DSMTG_SDK_PATH="$SDK" \
    -DCMAKE_BUILD_TYPE=Release \
    -DCMAKE_OSX_ARCHITECTURES=arm64 \
    -DPOLY_BUILD_GUI=ON \
    -DPOLY_BUILD_SMOKE_TEST=OFF

"$CMAKE" --build "$BUILD" --config Release --target Italosynth -j 8

BUNDLE="$BUILD/VST3/Release/Italosynth.vst3"

if [ ! -d "$BUNDLE" ]; then
    echo "The build made no bundle in $BUNDLE"
    exit 1
fi

mkdir -p "$HOME/Library/Audio/Plug-Ins/VST3"
rm -rf "$HOME/Library/Audio/Plug-Ins/VST3/Italosynth.vst3"
cp -R "$BUNDLE" "$HOME/Library/Audio/Plug-Ins/VST3/"

echo
echo "Installed: $HOME/Library/Audio/Plug-Ins/VST3/Italosynth.vst3"
echo "Now open Bitwig, Settings, Plug-ins, Rescan."
