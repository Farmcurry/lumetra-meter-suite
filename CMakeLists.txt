# =============================================================================
#  Lumetra Meter Suite - broadcast / mastering metering plugin
#  Build: VST3 + Standalone on all platforms, AU additionally on macOS.
# =============================================================================
cmake_minimum_required(VERSION 3.22)

project(LumetraMeterSuite VERSION 1.6.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(APPLE)
    # Universal binary (Apple Silicon + Intel) unless the user overrides it.
    if(NOT CMAKE_OSX_ARCHITECTURES)
        set(CMAKE_OSX_ARCHITECTURES "arm64;x86_64" CACHE STRING "" FORCE)
    endif()
    set(CMAKE_OSX_DEPLOYMENT_TARGET "10.15" CACHE STRING "Minimum macOS version")
endif()

# Windows: link the Microsoft C++ runtime statically, so the plug-in and app run on
# machines that don't have the matching "Visual C++ Redistributable" installed
# (e.g. studio / lab computers). Must be set before JUCE and our targets are created.
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

option(LUMETRA_BUILD_TESTS "Build the DSP unit tests (EBU Tech 3341/3342)" ON)
# AAX (Pro Tools). JUCE 8 bundles the AAX SDK, so no separate download is needed to build.
# AAX is only available on Windows and macOS.
option(LUMETRA_BUILD_AAX "Build the AAX plug-in for Pro Tools (Windows / macOS)" ON)
option(LUMETRA_COPY_AFTER_BUILD "Copy plugins to the system plugin folders after building" OFF)
set(LUMETRA_JUCE_DIR "" CACHE PATH "Optional path to a local JUCE checkout. If empty, JUCE is downloaded.")

# -----------------------------------------------------------------------------
#  JUCE
# -----------------------------------------------------------------------------
if(LUMETRA_JUCE_DIR)
    add_subdirectory(${LUMETRA_JUCE_DIR} ${CMAKE_BINARY_DIR}/JUCE EXCLUDE_FROM_ALL)
else()
    include(FetchContent)
    FetchContent_Declare(JUCE
        GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
        GIT_TAG        8.0.4
        GIT_SHALLOW    TRUE)
    FetchContent_MakeAvailable(JUCE)
endif()

# -----------------------------------------------------------------------------
#  Plugin target
# -----------------------------------------------------------------------------
if(APPLE)
    set(LUMETRA_FORMATS AU VST3 Standalone)
else()
    set(LUMETRA_FORMATS VST3 Standalone)
endif()

if(LUMETRA_BUILD_AAX AND (APPLE OR WIN32))
    list(APPEND LUMETRA_FORMATS AAX)
endif()

juce_add_plugin(LumetraMeterSuite
    COMPANY_NAME                "Lumetra Audio"
    COMPANY_WEBSITE             "https://example.invalid/lumetra"
    BUNDLE_ID                   com.lumetra.metersuite
    PLUGIN_MANUFACTURER_CODE    Lmta
    PLUGIN_CODE                 Lms1
    PRODUCT_NAME                "Lumetra Meter Suite"
    VERSION                     ${PROJECT_VERSION}
    FORMATS                     ${LUMETRA_FORMATS}
    IS_SYNTH                    FALSE
    NEEDS_MIDI_INPUT            FALSE
    NEEDS_MIDI_OUTPUT           FALSE
    IS_MIDI_EFFECT              FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    VST3_CATEGORIES             Fx Analyzer
    AU_MAIN_TYPE                kAudioUnitType_Effect
    MICROPHONE_PERMISSION_ENABLED TRUE
    MICROPHONE_PERMISSION_TEXT  "Lumetra Meter Suite measures the audio input you select."
    # ---- AAX / Pro Tools ----
    AAX_IDENTIFIER              com.lumetra.metersuite
    AAX_CATEGORY                None
    # A stereo (or surround) meter must see all channels in ONE instance:
    # multi-mono would split a stereo track into independent mono meters.
    DISABLE_AAX_MULTI_MONO      TRUE
    COPY_PLUGIN_AFTER_BUILD     ${LUMETRA_COPY_AFTER_BUILD})

# All DSP sources are shared with the unit-test target below.
set(LUMETRA_DSP_SOURCES
    Source/DSP/KWeighting.cpp
    Source/DSP/LoudnessMeter.cpp
    Source/DSP/TruePeak.cpp
    Source/DSP/ChannelWeights.cpp
    Source/DSP/ThirdOctaveBank.cpp
    Source/DSP/SpectrumAnalyzer.cpp)

target_sources(LumetraMeterSuite PRIVATE
    ${LUMETRA_DSP_SOURCES}
    Source/DSP/AnalysisEngine.cpp
    Source/Plugin/Parameters.cpp
    Source/Plugin/PluginProcessor.cpp
    Source/Plugin/PluginEditor.cpp
    Source/Plugin/PresetManager.cpp
    Source/Plugin/StateController.cpp
    Source/UI/Theme.cpp
    Source/UI/Widgets.cpp
    Source/UI/Panel.cpp
    Source/UI/SplitContainer.cpp
    Source/UI/TopBar.cpp
    Source/UI/BottomBar.cpp
    Source/UI/LoudnessHistoryView.cpp
    Source/UI/LoudnessTilesView.cpp
    Source/UI/PeakRmsView.cpp
    Source/UI/GoniometerView.cpp
    Source/UI/VuMeterView.cpp
    Source/UI/SpectrumView.cpp
    Source/UI/SpectrogramView.cpp
    Source/UI/StereoHistoryView.cpp
    Source/UI/ColourMaps.cpp
    Source/UI/SettingsOverlay.cpp
    Source/UI/MainLayout.cpp
    Source/Standalone/StandaloneApp.cpp)

target_include_directories(LumetraMeterSuite PRIVATE Source)

target_compile_definitions(LumetraMeterSuite
    PUBLIC
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
        JUCE_VST3_CAN_REPLACE_VST2=0
        JUCE_DISPLAY_SPLASH_SCREEN=0
        # We provide our own standalone application (display picker, kiosk mode).
        JUCE_USE_CUSTOM_PLUGIN_STANDALONE_APP=1
        LUMETRA_VERSION_STRING="${PROJECT_VERSION}"
        # AAX: no AudioSuite (offline) variant - a pass-through meter is useless offline.
        JucePlugin_AAXDisableAudioSuite=1
        # AAX: ask Pro Tools to keep processing on silent tracks (no "dynamic plug-in
        # processing" suspension), so meters fall back to silence instead of freezing.
        JucePlugin_AAXDisableDynamicProcessing=1)

target_link_libraries(LumetraMeterSuite
    PRIVATE
        juce::juce_audio_utils
        juce::juce_dsp
        juce::juce_opengl
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)

# -----------------------------------------------------------------------------
#  Unit tests (console app, runs with CTest)
# -----------------------------------------------------------------------------
if(LUMETRA_BUILD_TESTS)
    enable_testing()
    juce_add_console_app(LumetraTests PRODUCT_NAME "LumetraTests")
    target_sources(LumetraTests PRIVATE
        ${LUMETRA_DSP_SOURCES}
        Tests/TestMain.cpp
        Tests/KWeightingTests.cpp
        Tests/GatingTests.cpp
        Tests/TruePeakTests.cpp)
    target_include_directories(LumetraTests PRIVATE Source Tests)
    target_compile_definitions(LumetraTests PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0)
    target_link_libraries(LumetraTests
        PRIVATE juce::juce_core juce::juce_audio_basics juce::juce_dsp
        PUBLIC  juce::juce_recommended_config_flags juce::juce_recommended_warning_flags)
    add_test(NAME LumetraDSPTests COMMAND LumetraTests)
endif()
