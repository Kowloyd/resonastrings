# RESONA STRINGS - Hybrid Physical Modeling String Ensemble
#
# Build layout
#   resona_dsp      : JUCE-free DSP and engine library (static). All sound
#                     generation lives here so it can be unit-tested without
#                     a plugin host and without JUCE.
#   ResonaStrings   : JUCE plugin target (AU on macOS, VST3, Standalone).
#   resona_tests    : JUCE-free unit tests for resona_dsp.
#
# NOTE: the JUCE-free part (resona_dsp, resona_tests, resona_benchmark) has
# been built and tested on Linux. The plugin targets have not been built yet.
# macOS: ./build_macos.sh (see README.md). No build is run automatically.

cmake_minimum_required(VERSION 3.22)

# macOS defaults (must be set before project()): universal binary, macOS 11+.
# Override on the command line, e.g. -DCMAKE_OSX_ARCHITECTURES=arm64.
if (CMAKE_HOST_APPLE)
    set(CMAKE_OSX_DEPLOYMENT_TARGET "11.0" CACHE STRING "Minimum macOS version")
    set(CMAKE_OSX_ARCHITECTURES "arm64;x86_64" CACHE STRING "macOS architectures")
endif()

project(ResonaStrings
    VERSION 0.1.0
    DESCRIPTION "Hybrid physical modeling orchestral string ensemble"
    LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)

# MSVC: sources are UTF-8 (kept ASCII, but be explicit), large objects
# (parameter layout), standard conformance.
if (MSVC)
    add_compile_options(/utf-8 /bigobj /permissive- /Zc:__cplusplus)
endif()

option(RESONA_BUILD_PLUGIN "Build the JUCE plugin targets" ON)
option(RESONA_BUILD_PRESET_QC "Build the factory preset audio checker (needs the plugin build)" OFF)
option(RESONA_BUILD_TESTS  "Build the JUCE-free DSP unit tests" ON)
option(RESONA_FETCH_JUCE   "Download JUCE with FetchContent if RESONA_JUCE_PATH is missing" ON)

set(RESONA_JUCE_PATH "${CMAKE_CURRENT_SOURCE_DIR}/external/JUCE"
    CACHE PATH "Path to a local JUCE checkout (git submodule recommended)")
set(RESONA_JUCE_TAG "8.0.4" CACHE STRING "JUCE git tag used when fetching")

# -----------------------------------------------------------------------------
# JUCE-free DSP core
# -----------------------------------------------------------------------------
add_library(resona_dsp STATIC
    Source/dsp/BodyResonator.cpp
    Source/dsp/BowedString.cpp
    Source/dsp/SpectralResidual.cpp
    Source/engine/StringVoice.cpp
    Source/engine/SectionEngine.cpp
    Source/engine/EnsembleModel.cpp
    Source/engine/Articulation.cpp
    Source/engine/BowGesture.cpp
    Source/engine/SectionDefinitions.cpp
    Source/engine/ResonaEngine.cpp
    Source/engine/Conductor.cpp
    Source/mix/MixTypes.cpp
    Source/mix/SectionStrip.cpp
    Source/mix/MasterBus.cpp
    Source/mix/Reverb.cpp
    Source/mix/Convolution.cpp
    Source/presets/FactoryPresets.cpp
    Source/perf/PerformanceTypes.cpp
    Source/perf/Arpeggiator.cpp
    Source/perf/PerformanceRouter.cpp
)

target_include_directories(resona_dsp PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/Source")

if (MSVC)
    target_compile_options(resona_dsp PRIVATE /W4 /fp:fast)
else()
    target_compile_options(resona_dsp PRIVATE -Wall -Wextra -Wpedantic)
endif()

# -----------------------------------------------------------------------------
# JUCE plugin
# -----------------------------------------------------------------------------
if (RESONA_BUILD_PLUGIN)
    if (EXISTS "${RESONA_JUCE_PATH}/CMakeLists.txt")
        add_subdirectory("${RESONA_JUCE_PATH}" JUCE EXCLUDE_FROM_ALL)
    elseif (RESONA_FETCH_JUCE)
        include(FetchContent)
        FetchContent_Declare(juce
            GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
            GIT_TAG        ${RESONA_JUCE_TAG}
            GIT_SHALLOW    TRUE)
        FetchContent_MakeAvailable(juce)
    else()
        message(FATAL_ERROR
            "JUCE not found at ${RESONA_JUCE_PATH}. Add it as a submodule "
            "(git submodule add https://github.com/juce-framework/JUCE.git external/JUCE) "
            "or enable RESONA_FETCH_JUCE.")
    endif()

    set(RESONA_FORMATS VST3 Standalone)
    if (APPLE)
        list(PREPEND RESONA_FORMATS AU)
    endif()

    juce_add_plugin(ResonaStrings
        COMPANY_NAME                "Resona Audio"
        BUNDLE_ID                   "com.resona-audio.resona-strings"
        PRODUCT_NAME                "Resona Strings"
        PLUGIN_MANUFACTURER_CODE    Rsna
        PLUGIN_CODE                 RsSt
        IS_SYNTH                    TRUE
        NEEDS_MIDI_INPUT            TRUE
        NEEDS_MIDI_OUTPUT           FALSE
        IS_MIDI_EFFECT              FALSE
        EDITOR_WANTS_KEYBOARD_FOCUS FALSE
        COPY_PLUGIN_AFTER_BUILD     FALSE
        AU_MAIN_TYPE                kAudioUnitType_MusicDevice
        VST3_CATEGORIES             Instrument Synth
        FORMATS                     ${RESONA_FORMATS})


    set(RESONA_PLUGIN_SOURCES
        Source/plugin/PluginProcessor.cpp
        Source/plugin/PluginEditor.cpp
        Source/plugin/PresetManager.cpp
        Source/params/ParameterLayout.cpp
        Source/params/PerformanceParameters.cpp
        Source/params/ConductorParameters.cpp
        Source/params/MixParameters.cpp
        Source/gui/ResonaLookAndFeel.cpp
        Source/gui/SectionPanel.cpp
        Source/gui/PhysicalPage.cpp
        Source/gui/EnsemblePage.cpp
        Source/gui/ArticulationPage.cpp
        Source/gui/AdsrPage.cpp
        Source/gui/PerformancePage.cpp
        Source/gui/ArpPage.cpp
        Source/gui/SequencerPage.cpp
        Source/gui/ConductorPage.cpp
        Source/gui/StagePage.cpp
        Source/gui/MixerPage.cpp
        Source/gui/ReverbPage.cpp
        Source/gui/PresetBar.cpp
    )
    target_sources(ResonaStrings PRIVATE ${RESONA_PLUGIN_SOURCES})

    target_compile_definitions(ResonaStrings PUBLIC
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
        JUCE_VST3_CAN_REPLACE_VST2=0
        JUCE_DISPLAY_SPLASH_SCREEN=0)

    target_link_libraries(ResonaStrings
        PRIVATE
            resona_dsp
            juce::juce_audio_utils
            juce::juce_audio_processors
            juce::juce_dsp
        PUBLIC
            juce::juce_recommended_config_flags
            juce::juce_recommended_lto_flags
            juce::juce_recommended_warning_flags)

    # Optional: offline audio check of all 200 factory presets through the
    # real processor (renders each preset, checks finite / bounded / audible
    # / silent after release). Build only when asked: -DRESONA_BUILD_PRESET_QC=ON
    if (RESONA_BUILD_PRESET_QC)
        juce_add_console_app(ResonaPresetQC PRODUCT_NAME "Resona Preset QC")
        target_sources(ResonaPresetQC PRIVATE Tools/PresetQC.cpp ${RESONA_PLUGIN_SOURCES})
        target_compile_definitions(ResonaPresetQC PRIVATE
            JucePlugin_Name="Resona Strings" JucePlugin_VersionString="${PROJECT_VERSION}"
            JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0)
        target_link_libraries(ResonaPresetQC PRIVATE resona_dsp juce::juce_audio_utils juce::juce_dsp
                              juce::juce_recommended_config_flags)
    endif()
endif()

# -----------------------------------------------------------------------------
# Tests (no JUCE dependency)
# -----------------------------------------------------------------------------
if (RESONA_BUILD_TESTS)
    enable_testing()
    add_executable(resona_tests
        Tests/TestMain.cpp
        Tests/TestFractionalDelay.cpp
        Tests/TestBowedString.cpp
        Tests/TestSectionEngine.cpp
        Tests/TestPlayability.cpp
        Tests/TestSpectralResidual.cpp
        Tests/TestEnsemble.cpp
        Tests/TestArticulations.cpp
        Tests/TestExpression.cpp
        Tests/TestPerformance.cpp
        Tests/TestConductor.cpp
        Tests/TestMixer.cpp
        Tests/TestPresets.cpp
        Tests/TestStability.cpp)
    target_link_libraries(resona_tests PRIVATE resona_dsp)

    add_executable(resona_benchmark Tools/Benchmark.cpp)
    target_link_libraries(resona_benchmark PRIVATE resona_dsp)
    target_include_directories(resona_tests PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/Tests")
    add_test(NAME resona_tests COMMAND resona_tests)
endif()
