# Resona Strings - Windows build (VST3, Standalone), x64.
#
#   .\build_windows.ps1                   Release build
#   .\build_windows.ps1 -Tests            run the JUCE-free unit tests first
#   .\build_windows.ps1 -Install          copy the VST3 to the per-user VST3 folder
#   .\build_windows.ps1 -InstallSystem    copy the VST3 to C:\Program Files\Common Files\VST3 (run as administrator)
#   .\build_windows.ps1 -Debug            Debug configuration
#
# If PowerShell refuses to run scripts:
#   powershell -ExecutionPolicy Bypass -File .\build_windows.ps1 -Tests
#
# The full log is written to build-win\build-log.txt. If the build fails,
# send that file (or the lines with "error").

param(
    [switch]$Tests,
    [switch]$Install,
    [switch]$InstallSystem,
    [switch]$Debug
)

# "Continue": native tools write progress to stderr, which Windows PowerShell 5
# would otherwise turn into terminating errors. Exit codes are checked instead.
$ErrorActionPreference = "Continue"
Set-Location -Path $PSScriptRoot
$Config = if ($Debug) { "Debug" } else { "Release" }

function Require($cmd, $hint) {
    if (-not (Get-Command $cmd -ErrorAction SilentlyContinue)) {
        Write-Host "Missing: $cmd ($hint)" -ForegroundColor Red
        exit 1
    }
}
Require "cmake" "install CMake 3.22+ from https://cmake.org/download and tick 'Add CMake to PATH'"
Require "git"   "install Git for Windows from https://git-scm.com"

# Visual Studio 2022 or newer with the C++ workload (vswhere ships with the VS installer).
$vswhere = Join-Path ${env:ProgramFiles(x86)} "Microsoft Visual Studio\Installer\vswhere.exe"
if (-not (Test-Path $vswhere)) {
    Write-Host "Visual Studio 2022 not found. Install it (Community is fine) with 'Desktop development with C++'." -ForegroundColor Red
    exit 1
}
$vs    = & $vswhere -latest -version "[17.0," -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property displayName
$vsVer = & $vswhere -latest -version "[17.0," -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationVersion
if (-not $vs) {
    Write-Host "Visual Studio 2022+ is installed without the C++ tools. Add 'Desktop development with C++' in the Visual Studio Installer." -ForegroundColor Red
    exit 1
}
Write-Host "== $vs, $(cmake --version | Select-Object -First 1)"

$major = [int]($vsVer.Split('.')[0])
$Generator = switch ($major) {
    17      { "Visual Studio 17 2022" }
    18      { "Visual Studio 18 2026" }
    default { "Visual Studio 17 2022" }
}
Write-Host "== CMake generator: $Generator"

if ($Tests) {
    Write-Host "== Unit tests (JUCE-free engine)"
    cmake -S . -B build-win-tests -G $Generator -A x64 -DRESONA_BUILD_PLUGIN=OFF
    if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
    cmake --build build-win-tests --config Release --parallel
    if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
    & .\build-win-tests\Release\resona_tests.exe
    if ($LASTEXITCODE -ne 0) { Write-Host "Unit tests failed" -ForegroundColor Red; exit $LASTEXITCODE }
}

New-Item -ItemType Directory -Force -Path build-win | Out-Null
$Log = "build-win\build-log.txt"

Write-Host "== Configure ($Config, x64). JUCE 8.0.4 is downloaded on the first run unless external\JUCE exists."
cmake -S . -B build-win -G $Generator -A x64 -DRESONA_BUILD_TESTS=OFF 2>&1 | Tee-Object -FilePath $Log
if ($LASTEXITCODE -ne 0) { Write-Host "Configure failed, see $Log" -ForegroundColor Red; exit $LASTEXITCODE }

Write-Host "== Build (several minutes the first time)"
cmake --build build-win --config $Config --target ResonaStrings_All --parallel 2>&1 | Tee-Object -FilePath $Log -Append
$status = $LASTEXITCODE
if ($status -ne 0) {
    Write-Host ""
    Write-Host "== BUILD FAILED. First errors:" -ForegroundColor Red
    Select-String -Path $Log -Pattern " error " | Select-Object -First 40 | ForEach-Object { $_.Line }
    Write-Host ""
    Write-Host "Full log: $Log"
    exit $status
}

$Art  = "build-win\ResonaStrings_artefacts\$Config"
$Vst3 = Join-Path $Art "VST3\Resona Strings.vst3"
$App  = Join-Path $Art "Standalone\Resona Strings.exe"
Write-Host "== Built:"
Get-Item $Vst3, $App -ErrorAction SilentlyContinue | ForEach-Object { Write-Host "   $($_.FullName)" }

if ($Install -or $InstallSystem) {
    $target = if ($InstallSystem) { Join-Path $env:CommonProgramFiles "VST3" } else { Join-Path $env:LOCALAPPDATA "Programs\Common\VST3" }
    New-Item -ItemType Directory -Force -Path $target | Out-Null
    $dest = Join-Path $target "Resona Strings.vst3"
    if (Test-Path $dest) { Remove-Item -Recurse -Force $dest }
    Copy-Item -Recurse $Vst3 $dest
    Write-Host "== Installed to $dest"
    if (-not $InstallSystem) {
        Write-Host "   (per-user VST3 folder; most hosts scan it, otherwise add it in the host's plug-in folders or use -InstallSystem)"
    }
}
