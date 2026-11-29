cmake_minimum_required(VERSION 3.22)

set(CMAKE_OSX_DEPLOYMENT_TARGET "10.13" CACHE STRING "Minimum macOS version")

project(UnclePecos VERSION 1.0.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

option(UNCLEPECOS_BUILD_TESTS "Build the offline DSP test" ON)
option(UNCLEPECOS_MINIMAL_X11 "Linux: build without Xrandr/Xinerama/Xcursor headers" OFF)
set(JUCE_PATH "" CACHE PATH "Path to a local JUCE checkout (leave empty to download JUCE 8)")

# ---------------------------------------------------------------- JUCE
if(JUCE_PATH)
    add_subdirectory(${JUCE_PATH} ${CMAKE_BINARY_DIR}/JUCE)
else()
    include(FetchContent)
    FetchContent_Declare(JUCE
        GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
        GIT_TAG        8.0.4
        GIT_SHALLOW    ON)
    FetchContent_MakeAvailable(JUCE)
endif()

# ---------------------------------------------------------------- plugin
set(UNCLEPECOS_FORMATS VST3)
if(APPLE)
    list(APPEND UNCLEPECOS_FORMATS AU)   # free bonus for Logic / GarageBand users
endif()

juce_add_plugin(UnclePecos
    COMPANY_NAME              "Uncle Pecos Audio"
    BUNDLE_ID                 com.unclepecos.unclepecos
    PLUGIN_MANUFACTURER_CODE  Pcos
    PLUGIN_CODE               Upc1
    FORMATS                   ${UNCLEPECOS_FORMATS}
    PRODUCT_NAME              "Uncle Pecos"
    IS_SYNTH                  FALSE
    NEEDS_MIDI_INPUT          FALSE
    NEEDS_MIDI_OUTPUT         FALSE
    IS_MIDI_EFFECT            FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    VST3_CATEGORIES           Fx Filter
    AU_MAIN_TYPE              kAudioUnitType_Effect
    COPY_PLUGIN_AFTER_BUILD   FALSE)

target_sources(UnclePecos PRIVATE
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp)

target_include_directories(UnclePecos PRIVATE Source)

target_compile_definitions(UnclePecos PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_REPORT_APP_USAGE=0)

if(UNCLEPECOS_MINIMAL_X11)
    target_compile_definitions(UnclePecos PUBLIC JUCE_USE_XRANDR=0 JUCE_USE_XINERAMA=0 JUCE_USE_XCURSOR=0)
endif()

target_link_libraries(UnclePecos
    PRIVATE
        juce::juce_audio_processors
        juce::juce_gui_basics
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)

# ---------------------------------------------------------------- tests
if(UNCLEPECOS_BUILD_TESTS)
    add_executable(UnclePecosEngineTest tests/EngineTest.cpp)
    target_include_directories(UnclePecosEngineTest PRIVATE Source)
    if(MSVC)
        target_compile_options(UnclePecosEngineTest PRIVATE /fp:fast)
    endif()
endif()
