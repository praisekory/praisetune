#!/bin/bash
# Builds PraiseTune.vst3 on macOS (universal: Apple Silicon + Intel).
# Needs: Xcode Command Line Tools (xcode-select --install) and CMake (brew install cmake).
set -e
cd "$(dirname "$0")"

echo "=== Configuring (first run downloads JUCE, takes a few minutes) ==="
cmake -B build -DCMAKE_BUILD_TYPE=Release

echo "=== Building Release ==="
cmake --build build --config Release --target PraiseTune_VST3 -j 8

OUT="build/PraiseTune_artefacts/Release/VST3/PraiseTune.vst3"
DEST="$HOME/Library/Audio/Plug-Ins/VST3"

mkdir -p "$DEST"
rm -rf "$DEST/PraiseTune.vst3"
cp -R "$OUT" "$DEST/"
# ad-hoc sign + clear quarantine so the DAW will load an unsigned local build
codesign --force --deep -s - "$DEST/PraiseTune.vst3"
xattr -cr "$DEST/PraiseTune.vst3" || true

echo
echo "Done! Installed to $DEST/PraiseTune.vst3"
echo "In FL Studio: Options > Manage plugins > Find plugins, then look for \"PraiseTune\"."
