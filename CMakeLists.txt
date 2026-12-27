# PROBLEM 12 - the plugin (VST3, AU on the Mac, LV2 on Linux) and the standalone app, with JUCE 8.
#   cmake -B build -DCMAKE_BUILD_TYPE=Release && cmake --build build --config Release
# JUCE comes from GitHub (or -DP12_JUCE_DIR=/path/to/JUCE).
cmake_minimum_required(VERSION 3.22)

if(APPLE)
    set(CMAKE_OSX_DEPLOYMENT_TARGET "10.13" CACHE STRING "")
    if(NOT CMAKE_OSX_ARCHITECTURES)
        set(CMAKE_OSX_ARCHITECTURES "arm64;x86_64" CACHE STRING "" FORCE)
    endif()
endif()
# Windows: build the MSVC runtime into the plugin (no MSVCP140.dll needed). Must be set before project(),
# and MSVC is not known yet there, so check WIN32. Otherwise hosts with an older runtime DLL fail to scan it.
if(WIN32)
    set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
endif()

# the version the DAW shows: the release's (it said 1.0.0 for good)
file(STRINGS VERSION P12_VERSION LIMIT_COUNT 1)
project(PROBLEM12 VERSION ${P12_VERSION} LANGUAGES C CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

set(P12_JUCE_DIR "" CACHE PATH "a JUCE checkout (empty: from GitHub)")
if(P12_JUCE_DIR)
    add_subdirectory(${P12_JUCE_DIR} juce)
else()
    include(FetchContent)
    FetchContent_Declare(juce
        GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
        GIT_TAG 8.0.15
        GIT_SHALLOW TRUE)
    FetchContent_MakeAvailable(juce)
endif()

set(P12_FORMATS VST3 Standalone)
if(P12_LOCAL_TEST)
    set(P12_FORMATS VST3)
endif()
if(APPLE)
    list(APPEND P12_FORMATS AU)
endif()
if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    list(APPEND P12_FORMATS LV2)
endif()

juce_add_plugin(Problem12
    ICON_BIG "${CMAKE_CURRENT_SOURCE_DIR}/res/icon.png"    # the app icon (tools/icon/make_icon.py in swtd-common)
    PRODUCT_NAME "PROBLEM 12"
    COMPANY_NAME "swtdr34mz"
    BUNDLE_ID "com.swtdr34mz.problem12"
    LV2URI "https://github.com/swtdr34mz-afk/PROBLEM-12"
    PLUGIN_MANUFACTURER_CODE Swtd
    PLUGIN_CODE Pb12
    FORMATS ${P12_FORMATS}
    IS_SYNTH TRUE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE
    VST3_CATEGORIES Instrument Synth
    AU_MAIN_TYPE kAudioUnitType_MusicDevice
    MICROPHONE_PERMISSION_ENABLED FALSE
    # the standalone's Audio/MIDI settings have a "Bluetooth MIDI" button; without this text macOS kills the app
    BLUETOOTH_PERMISSION_ENABLED TRUE
    BLUETOOTH_PERMISSION_TEXT "PROBLEM 12 uses Bluetooth to connect Bluetooth MIDI keyboards and controllers.")

juce_add_binary_data(Problem12Data SOURCES
    fonts/FiraSans-SemiBold.ttf
    fonts/FiraSans-Bold.ttf
    fonts/FiraSans-ExtraBold.ttf
    fonts/AnonymousPro-Bold.ttf
    fonts/UncialAntiqua-Regular.ttf
    fonts/ZenDots-Regular.ttf
    res/swtdr34mz-tag.png)

set(P12_ENGINE dsp/Engine.cpp dsp/Params.cpp dsp/Presets.cpp dsp/Waves.cpp dsp/Syx.cpp)
target_sources(Problem12 PRIVATE
    swtd-remote/SwtdRemote.cpp
    src/PluginProcessor.cpp
    src/PluginEditor.cpp
    src/ui/Look.cpp
    src/ui/Render.cpp
    ${P12_ENGINE})

target_include_directories(Problem12 PRIVATE dsp src swtd-remote)

target_compile_definitions(Problem12 PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0)

target_link_libraries(Problem12 PRIVATE
    Problem12Data
    juce::juce_audio_utils
    PUBLIC
    juce::juce_recommended_config_flags
    juce::juce_recommended_lto_flags
    juce::juce_recommended_warning_flags)

# a picture of the editor, without a window (tools/snapshot.cpp): -DP12_SNAPSHOT=ON
option(P12_SNAPSHOT "build Problem12Shot, the editor's picture" OFF)
if(P12_SNAPSHOT)
    juce_add_console_app(Problem12Shot PRODUCT_NAME "Problem12Shot")
    target_sources(Problem12Shot PRIVATE tools/snapshot.cpp swtd-remote/SwtdRemote.cpp src/PluginProcessor.cpp src/PluginEditor.cpp src/ui/Look.cpp src/ui/Render.cpp ${P12_ENGINE})
    target_include_directories(Problem12Shot PRIVATE dsp src swtd-remote)
    target_compile_definitions(Problem12Shot PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_STANDALONE_APPLICATION=1
        JucePlugin_Build_Standalone=0)
    target_link_libraries(Problem12Shot PRIVATE Problem12Data juce::juce_audio_utils juce::juce_recommended_config_flags)
endif()
