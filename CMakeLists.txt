cmake_minimum_required(VERSION 3.22)
project(SuperPattern VERSION 1.0.0)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Use a local JUCE checkout if given (-DJUCE_PATH=...), otherwise download it.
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

if(APPLE)
    set(PG_FORMATS AU VST3 Standalone)
else()
    set(PG_FORMATS VST3 Standalone)
endif()

juce_add_plugin(SuperPattern
    COMPANY_NAME "Omid"
    BUNDLE_ID "com.omid.superpattern"
    PLUGIN_MANUFACTURER_CODE Omdx
    PLUGIN_CODE SpPt
    FORMATS ${PG_FORMATS}
    PRODUCT_NAME "SuperPattern"
    IS_SYNTH TRUE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT TRUE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD TRUE
    AU_MAIN_TYPE kAudioUnitType_MusicDevice
    VST3_CATEGORIES Instrument Generator)

target_sources(SuperPattern PRIVATE
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp
    Source/DeviceRegistry.cpp
    Source/DrumSequencer.cpp
    Source/UI/Theme.cpp
    Source/UI/DeviceComponent.cpp
    Source/UI/DeviceUIRegistry.cpp
    Source/UI/DrumSequencerUI.cpp)

target_compile_definitions(SuperPattern PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0)

target_link_libraries(SuperPattern
    PRIVATE juce::juce_audio_utils juce::juce_audio_devices
    PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_lto_flags juce::juce_recommended_warning_flags)








