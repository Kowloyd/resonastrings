# Building on macOS

## Requirements

- macOS 12 or newer to build (the plugin runs on macOS 11+), Apple Silicon or Intel.
- Xcode 14 or newer (App Store), opened once to accept the licence, then
  `sudo xcode-select -s /Applications/Xcode.app`.
- CMake 3.22+ (`brew install cmake`) and git.
- Internet on the first configure: JUCE 8.0.4 is downloaded (or put a JUCE
  checkout in `external/JUCE`, see README "Creating the Git repository").

## Build

```bash
cd resona-strings
./build_macos.sh --tests            # unit tests, then AU + VST3 + Standalone (universal)
./build_macos.sh --auval            # build, install to ~/Library/Audio/Plug-Ins, run auval
./build_macos.sh --arch arm64       # faster build for Apple Silicon only
```

Results: `build-mac/ResonaStrings_artefacts/Release/` - `AU/Resona Strings.component`,
`VST3/Resona Strings.vst3`, `Standalone/Resona Strings.app`. The script signs
them ad hoc so they load on your Mac. Log: `build-mac/build-log.txt`.

Manual equivalent:

```bash
cmake -S . -B build-mac -G Xcode -DCMAKE_OSX_ARCHITECTURES="arm64;x86_64" -DCMAKE_OSX_DEPLOYMENT_TARGET=11.0
cmake --build build-mac --config Release --target ResonaStrings_All
```

## First checks after a successful build

1. Standalone app: Settings -> MIDI input, play; every page at 100 % and 150 %.
2. `auval -v aumu RsSt Rsna` must end with "AU VALIDATION SUCCEEDED".
3. Logic Pro (AU), Ableton Live / Reaper / Cubase (VST3): load, play,
   automate, save and reopen a project, enable outputs 2-5.
4. Optional: `-DRESONA_BUILD_PRESET_QC=ON` and run the preset checker.

## Status of this build

- The engine and its 104 tests build and pass (Linux, GCC 13 and Clang 18).
- The plugin sources type-check with Clang against a declaration-only
  subset of the JUCE 8 API (`Tools/syntax-check/check.sh`), which already
  caught and fixed real errors. The real JUCE build has not run yet, so a
  few API mismatches are still possible; send the first errors from
  `build-mac/build-log.txt`.

## Troubleshooting

- "No CMAKE_CXX_COMPILER": run `sudo xcode-select -s /Applications/Xcode.app`.
- JUCE download fails: clone it yourself:
  `git clone --branch 8.0.4 --depth 1 https://github.com/juce-framework/JUCE.git external/JUCE`.
- Logic does not list the plugin: `killall -9 AudioComponentRegistrar`, then
  rescan in Logic's Plug-in Manager; check auval.
- "cannot be opened because the developer cannot be verified" (plugins
  copied from another Mac): `xattr -dr com.apple.quarantine "<bundle>"`.

## Distribution (later)

Other Macs need the bundles signed with a Developer ID Application
certificate (Apple Developer Program), the hardened runtime, and
notarization:

```bash
codesign --force --deep --options runtime --timestamp --sign "Developer ID Application: <Name> (<TEAM>)" "<bundle>"
ditto -c -k --keepParent "<bundle>" bundle.zip
xcrun notarytool submit bundle.zip --apple-id <id> --team-id <TEAM> --password <app-specific> --wait
xcrun stapler staple "<bundle>"
```

An installer (pkg) is not part of this project yet.
