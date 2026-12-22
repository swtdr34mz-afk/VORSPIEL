# VORSPIEL — the plugin (VST3, AU on the Mac, LV2 on Linux) and the standalone app, with JUCE 8.
#   cmake -B build -DCMAKE_BUILD_TYPE=Release && cmake --build build --config Release
# JUCE comes from GitHub (or -DVORSPIEL_JUCE_DIR=/path/to/JUCE).
cmake_minimum_required(VERSION 3.22)

if(APPLE)
    set(CMAKE_OSX_DEPLOYMENT_TARGET "10.13" CACHE STRING "")
    if(NOT CMAKE_OSX_ARCHITECTURES)
        set(CMAKE_OSX_ARCHITECTURES "arm64;x86_64" CACHE STRING "" FORCE)
    endif()
endif()
# Windows: the MSVC runtime built in (no MSVCP140.dll needed)
if(WIN32)
    set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
endif()

# the version: the release's own number (VERSION), also the one the DAW shows
file(STRINGS "${CMAKE_CURRENT_SOURCE_DIR}/VERSION" PLUGIN_VERSION LIMIT_COUNT 1)
string(STRIP "${PLUGIN_VERSION}" PLUGIN_VERSION)
project(VORSPIEL VERSION ${PLUGIN_VERSION} LANGUAGES C CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

set(VORSPIEL_JUCE_DIR "" CACHE PATH "a JUCE checkout (empty: from GitHub)")
if(VORSPIEL_JUCE_DIR)
    add_subdirectory(${VORSPIEL_JUCE_DIR} juce)
else()
    include(FetchContent)
    FetchContent_Declare(juce
        GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
        GIT_TAG 8.0.15
        GIT_SHALLOW TRUE)
    FetchContent_MakeAvailable(juce)
endif()

set(VORSPIEL_FORMATS VST3 Standalone)
if(VORSPIEL_LOCAL_TEST)
    set(VORSPIEL_FORMATS VST3)
endif()
if(APPLE)
    list(APPEND VORSPIEL_FORMATS AU)
endif()
if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    list(APPEND VORSPIEL_FORMATS LV2)
endif()

juce_add_plugin(Vorspiel
    ICON_BIG "${CMAKE_CURRENT_SOURCE_DIR}/res/icon.png"    # the app icon (tools/icon/make_icon.py in swtd-common)
    PRODUCT_NAME "VORSPIEL"
    COMPANY_NAME "swtdr34mz"
    BUNDLE_ID "com.swtdr34mz.vorspiel"
    LV2URI "https://github.com/swtdr34mz-afk/VORSPIEL"
    PLUGIN_MANUFACTURER_CODE Swtd
    PLUGIN_CODE Vspl
    FORMATS ${VORSPIEL_FORMATS}
    IS_SYNTH TRUE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE
    VST3_CATEGORIES Instrument Synth
    AU_MAIN_TYPE kAudioUnitType_MusicDevice
    MICROPHONE_PERMISSION_ENABLED FALSE
    BLUETOOTH_PERMISSION_ENABLED TRUE
    BLUETOOTH_PERMISSION_TEXT "VORSPIEL uses Bluetooth to connect Bluetooth MIDI keyboards and controllers.")

juce_add_binary_data(VorspielData SOURCES
    fonts/Barlow-Medium.ttf
    fonts/Barlow-SemiBold.ttf
    fonts/Barlow-Bold.ttf
    fonts/ShareTechMono-Regular.ttf
    res/parts/knob0.png
    res/parts/knob1.png
    res/parts/knob2.png
    res/parts/knob3.png
    res/parts/cutoff.png
    res/parts/led0.png
    res/parts/led1.png
    res/parts/key0.png
    res/parts/key1.png
    res/parts/lever2_0.png
    res/parts/lever2_1.png
    res/parts/lever3_0.png
    res/parts/lever3_1.png
    res/parts/lever3_2.png
    res/parts/lever4_0.png
    res/parts/lever4_1.png
    res/parts/lever4_2.png
    res/parts/lever4_3.png
    res/swtdr34mz-tag.png)

set(VS_SOURCES src/PluginProcessor.cpp src/PluginEditor.cpp src/ui/Look.cpp dsp/Engine.cpp dsp/Params.cpp dsp/Presets.cpp)
target_sources(Vorspiel PRIVATE ${VS_SOURCES})
target_include_directories(Vorspiel PRIVATE dsp src common)
target_compile_definitions(Vorspiel PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0)
target_link_libraries(Vorspiel PRIVATE
    VorspielData
    juce::juce_audio_utils
    PUBLIC
    juce::juce_recommended_config_flags
    juce::juce_recommended_lto_flags
    juce::juce_recommended_warning_flags)

# the engine's tests (no JUCE): ctest, or build/vorspiel_engine_tests
enable_testing()
add_executable(vorspiel_engine_tests tests/engine_tests.cpp dsp/Engine.cpp dsp/Params.cpp dsp/Presets.cpp)
target_include_directories(vorspiel_engine_tests PRIVATE dsp common)
add_test(NAME engine COMMAND vorspiel_engine_tests)

# the editor's picture without a window (tools/snapshot.cpp): -DVORSPIEL_SNAPSHOT=ON
option(VORSPIEL_PTEST "build the program tests" OFF)
if(VORSPIEL_PTEST)
    juce_add_console_app(VorspielProgramTests PRODUCT_NAME "VorspielProgramTests")
    target_sources(VorspielProgramTests PRIVATE tests/program_tests.cpp ${VS_SOURCES})
    target_include_directories(VorspielProgramTests PRIVATE dsp src common)
    target_compile_definitions(VorspielProgramTests PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_STANDALONE_APPLICATION=1
        JucePlugin_Build_Standalone=0)
    target_link_libraries(VorspielProgramTests PRIVATE VorspielData juce::juce_audio_utils juce::juce_recommended_config_flags)
endif()
option(VORSPIEL_SNAPSHOT "build VorspielShot" OFF)
if(VORSPIEL_SNAPSHOT)
    juce_add_console_app(VorspielShot PRODUCT_NAME "VorspielShot")
    target_sources(VorspielShot PRIVATE tools/snapshot.cpp ${VS_SOURCES})
    target_include_directories(VorspielShot PRIVATE dsp src common)
    target_compile_definitions(VorspielShot PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_STANDALONE_APPLICATION=1
        JucePlugin_Build_Standalone=0)
    target_link_libraries(VorspielShot PRIVATE VorspielData juce::juce_audio_utils juce::juce_recommended_config_flags)
endif()

# the plugin standard, measured (common/tools): -DSWTD_STANDARD=ON
include(${CMAKE_CURRENT_SOURCE_DIR}/common/tools/standard.cmake)
