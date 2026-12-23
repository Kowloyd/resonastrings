# Building on Windows

## Requirements

- Windows 10 or 11, x64.
- Visual Studio 2022 (Community is fine) with **Desktop development with C++**.
- CMake 3.22+ (tick "Add CMake to the system PATH") and Git for Windows.
- Internet on the first configure: JUCE 8.0.4 is downloaded (or put a JUCE
  checkout in `external\JUCE`).

## Build

In PowerShell, in the project folder:

```powershell
.\build_windows.ps1 -Tests -Install
```

(If scripts are blocked: `powershell -ExecutionPolicy Bypass -File .\build_windows.ps1 -Tests -Install`.)

This runs the 104 engine tests, builds the VST3 and the Standalone app
(Release, x64) and copies the VST3 to the per-user folder
`%LOCALAPPDATA%\Programs\Common\VST3`. Use `-InstallSystem` (as
administrator) for `C:\Program Files\Common Files\VST3`. Results:
`build-win\ResonaStrings_artefacts\Release\`. Log: `build-win\build-log.txt`.

Manual equivalent:

```bat
cmake -S . -B build-win -G "Visual Studio 17 2022" -A x64
cmake --build build-win --config Release --target ResonaStrings_All
```

## First checks after a successful build

1. Standalone app: Options / Audio-MIDI settings: choose the audio device
   (WASAPI) and a MIDI input, play; check every page at 100 % and 150 %.
2. In a host (Cubase, Ableton Live, Reaper, FL Studio, Studio One): rescan,
   load, play, automate, save and reopen a project, enable outputs 2-5.
3. Optional: `-DRESONA_BUILD_PRESET_QC=ON` and run the preset checker.

## Notes

- AU is macOS-only; Windows gets VST3 and Standalone.
- ASIO in the Standalone app needs the Steinberg ASIO SDK (not included);
  WASAPI and DirectSound work without it. Inside a host the host's driver
  is used, ASIO included.
- The build uses `/utf-8 /bigobj /permissive-` (CMakeLists.txt). The sources
  are plain ASCII.
- Windows on ARM: not configured (x64 only); an ARM64 build would need
  `-A ARM64` and testing.

## Status of this build

The engine is plain C++20 and builds and passes its tests with GCC 13 and
Clang 18 (no compiler extensions, no variable-length arrays, no platform
headers). It has not been compiled with MSVC yet, and the plugin layer has
not been compiled with the real JUCE on any platform. Expect a short round
of fixes on the first build; send the first errors from `build-win\build-log.txt`.

## Distribution (later)

Signing with a code-signing certificate (`signtool sign /fd SHA256 /tr
<timestamp-url> /td SHA256 /a "Resona Strings.vst3\Contents\x86_64-win\Resona Strings.vst3"`)
and an installer (e.g. Inno Setup or WiX) are not part of the project yet.
