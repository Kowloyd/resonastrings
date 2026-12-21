#!/usr/bin/env bash
# Resona Strings - macOS build (AU, VST3, Standalone).
#
#   ./build_macos.sh                 universal (arm64 + x86_64) Release build
#   ./build_macos.sh --tests         run the JUCE-free unit tests first
#   ./build_macos.sh --install       copy AU / VST3 to ~/Library/Audio/Plug-Ins
#   ./build_macos.sh --auval         validate the AU (implies --install)
#   ./build_macos.sh --arch arm64    build only for Apple Silicon (faster)
#   ./build_macos.sh --debug         Debug configuration
#
# The full log is written to build-mac/build-log.txt. If the build fails,
# send that file (or the lines with "error:").

set -euo pipefail
cd "$(dirname "$0")"

CONFIG=Release
ARCHS="arm64;x86_64"
RUN_TESTS=0; INSTALL=0; AUVAL=0
while [[ $# -gt 0 ]]; do
    case "$1" in
        --tests)   RUN_TESTS=1 ;;
        --install) INSTALL=1 ;;
        --auval)   AUVAL=1; INSTALL=1 ;;
        --debug)   CONFIG=Debug ;;
        --arch)    shift; case "$1" in universal) ARCHS="arm64;x86_64" ;; *) ARCHS="$1" ;; esac ;;
        *) echo "Unknown option: $1"; exit 2 ;;
    esac
    shift
done

need() { command -v "$1" >/dev/null 2>&1 || { echo "Missing: $1 ($2)"; exit 1; }; }
need cmake "brew install cmake, or https://cmake.org/download (3.22 or newer)"
need xcodebuild "install Xcode 14 or newer from the App Store, then: sudo xcode-select -s /Applications/Xcode.app"
need git "comes with the Xcode command line tools: xcode-select --install"

echo "== CMake $(cmake --version | head -1 | awk '{print $3}'), $(xcodebuild -version | head -1), macOS $(sw_vers -productVersion)"

if [[ $RUN_TESTS -eq 1 ]]; then
    echo "== Unit tests (JUCE-free engine)"
    cmake -S . -B build-tests -DRESONA_BUILD_PLUGIN=OFF -DCMAKE_BUILD_TYPE=Release
    cmake --build build-tests -j "$(sysctl -n hw.ncpu)"
    ./build-tests/resona_tests
fi

mkdir -p build-mac
LOG=build-mac/build-log.txt
echo "== Configure (Xcode, $CONFIG, $ARCHS). JUCE ${RESONA_JUCE_TAG:-8.0.4} is downloaded on the first run unless external/JUCE exists."
cmake -S . -B build-mac -G Xcode \
      -DCMAKE_OSX_ARCHITECTURES="$ARCHS" \
      -DCMAKE_OSX_DEPLOYMENT_TARGET=11.0 \
      -DRESONA_BUILD_TESTS=OFF 2>&1 | tee "$LOG"

echo "== Build (this takes several minutes the first time)"
set +e
cmake --build build-mac --config "$CONFIG" --target ResonaStrings_All -- -quiet 2>&1 | tee -a "$LOG"
STATUS=${PIPESTATUS[0]}
set -e
if [[ $STATUS -ne 0 ]]; then
    echo
    echo "== BUILD FAILED. First errors:"
    grep -E "error:" "$LOG" | head -40 || true
    echo
    echo "Full log: $LOG"
    exit $STATUS
fi

ART="build-mac/ResonaStrings_artefacts/$CONFIG"
AU="$ART/AU/Resona Strings.component"
VST3="$ART/VST3/Resona Strings.vst3"
APP="$ART/Standalone/Resona Strings.app"

# Ad-hoc signature so the plugins load on this Mac (Apple Silicon requires a
# signature; distribution needs Developer ID + notarization, see docs/MACOS.md).
for b in "$AU" "$VST3" "$APP"; do
    [[ -e "$b" ]] && codesign --force --deep --sign - "$b"
done

echo "== Built:"
ls -d "$AU" "$VST3" "$APP" 2>/dev/null || true

if [[ $INSTALL -eq 1 ]]; then
    mkdir -p ~/Library/Audio/Plug-Ins/Components ~/Library/Audio/Plug-Ins/VST3
    rm -rf ~/Library/Audio/Plug-Ins/Components/"Resona Strings.component" ~/Library/Audio/Plug-Ins/VST3/"Resona Strings.vst3"
    cp -R "$AU" ~/Library/Audio/Plug-Ins/Components/
    cp -R "$VST3" ~/Library/Audio/Plug-Ins/VST3/
    echo "== Installed to ~/Library/Audio/Plug-Ins (Components, VST3)"
    # Make the Audio Unit cache see the new component.
    killall -9 AudioComponentRegistrar >/dev/null 2>&1 || true
fi

if [[ $AUVAL -eq 1 ]]; then
    echo "== auval"
    auval -v aumu RsSt Rsna | tee build-mac/auval-log.txt
    grep -q "AU VALIDATION SUCCEEDED" build-mac/auval-log.txt && echo "== AU validation succeeded" || { echo "== AU validation FAILED (build-mac/auval-log.txt)"; exit 1; }
fi
