# Building on Windows

## Requirements

- Windows 10 or 11, x64.
- Visual Studio 2022 or 2026 (Community is fine) with **Desktop development with C++**.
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

Built successfully on 26 Dec 2026 on a GitHub-hosted Windows runner
(Visual Studio 2026 / MSVC 19.52, CMake 4.5, JUCE 8.0.4, Release x64):
104/104 engine tests pass with MSVC, the VST3 and the Standalone app link,
and the VST3 moduleinfo step (which loads the plugin) succeeded. The build
script picks "Visual Studio 17 2022" or "Visual Studio 18 2026"
automatically. Not yet checked: playing it in hosts (see the checklist).

The CI workflow lives only on the `windows-build` branch
(`.github/workflows/windows-build.yml`): it runs when that branch is pushed,
uploads the VST3 + Standalone as the `ResonaStrings-Windows-x64` artifact and
writes the logs to the `windows-build-logs` branch. Nothing runs on `main`.

## Distribution (later)

Signing with a code-signing certificate (`signtool sign /fd SHA256 /tr
<timestamp-url> /td SHA256 /a "Resona Strings.vst3\Contents\x86_64-win\Resona Strings.vst3"`)
and an installer (e.g. Inno Setup or WiX) are not part of the project yet.
