cmake_minimum_required(VERSION 3.22)

project(SuperPattern VERSION 1.1.1 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

option(SP_COPY_PLUGINS       "Install the plugins into the user's plug-in folders after building" ON)
option(SP_BUILD_TESTS        "Build the engine tests (ctest)" OFF)
option(SP_BUILD_SCREENSHOTS  "Build the tool that renders the documentation screenshots" OFF)

# ---- JUCE -------------------------------------------------------------------------
# Use a local checkout with -DJUCE_PATH=/path/to/JUCE, otherwise it is downloaded.
if(DEFINED JUCE_PATH)
    add_subdirectory(${JUCE_PATH} JUCE)
else()
    include(FetchContent)
    FetchContent_Declare(JUCE
        GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
        GIT_TAG 8.0.9
        GIT_SHALLOW TRUE)
    FetchContent_MakeAvailable(JUCE)
endif()

# ---- Plugin -----------------------------------------------------------------------
if(APPLE)
    set(SP_FORMATS AU VST3 Standalone)
else()
    set(SP_FORMATS VST3 Standalone)
endif()

juce_add_plugin(SuperPattern
    VERSION ${PROJECT_VERSION}
    COMPANY_NAME "Toranux"
    COMPANY_WEBSITE "https://superpattern.toranux.com"
    BUNDLE_ID "com.toranux.superpattern"
    PLUGIN_MANUFACTURER_CODE Omdx
    PLUGIN_CODE SpPt
    FORMATS ${SP_FORMATS}
    PRODUCT_NAME "SuperPattern"
    ICON_BIG "${CMAKE_CURRENT_SOURCE_DIR}/packaging/icon/icon_1024.png"
    DESCRIPTION "MIDI pattern rack: step sequencers that play any instrument"
    IS_SYNTH TRUE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT TRUE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD ${SP_COPY_PLUGINS}
    AU_MAIN_TYPE kAudioUnitType_MusicDevice
    VST3_CATEGORIES Instrument Generator)

set(SP_ENGINE_SOURCES
    Source/PluginProcessor.cpp
    Source/DeviceRegistry.cpp
    Source/DrumSequencer.cpp
    Source/MelodySequencer.cpp)

set(SP_UI_SOURCES
    Source/PluginEditor.cpp
    Source/UI/Theme.cpp
    Source/UI/DeviceComponent.cpp
    Source/UI/DeviceUIRegistry.cpp
    Source/UI/DrumSequencerUI.cpp
    Source/UI/MelodySequencerUI.cpp)

target_sources(SuperPattern PRIVATE ${SP_ENGINE_SOURCES} ${SP_UI_SOURCES})

target_compile_definitions(SuperPattern PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    SP_VERSION_STRING="${PROJECT_VERSION}")

target_link_libraries(SuperPattern
    PRIVATE juce::juce_audio_utils juce::juce_audio_devices
    PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_lto_flags juce::juce_recommended_warning_flags)

# ---- Tests ------------------------------------------------------------------------
if(SP_BUILD_TESTS)
    enable_testing()
    # Plain executable linked to the plugin's shared code (a JUCE console app would redefine
    # JUCE_STANDALONE_APPLICATION).
    add_executable(SuperPatternTests tests/EngineTests.cpp)
    target_include_directories(SuperPatternTests PRIVATE Source)
    target_link_libraries(SuperPatternTests PRIVATE SuperPattern juce::juce_audio_utils juce::juce_audio_devices)
    add_test(NAME engine COMMAND SuperPatternTests)
endif()

# ---- Screenshot renderer (docs/images) --------------------------------------------
if(SP_BUILD_SCREENSHOTS)
    add_executable(SuperPatternScreenshots tools/RenderScreenshots.cpp)
    target_include_directories(SuperPatternScreenshots PRIVATE Source)
    target_link_libraries(SuperPatternScreenshots PRIVATE SuperPattern juce::juce_audio_utils juce::juce_audio_devices)
endif()
