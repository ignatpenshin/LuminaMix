cmake_minimum_required(VERSION 3.22)

project(LuminaMix VERSION 1.0.0 LANGUAGES CXX C)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# JUCE
add_subdirectory(external/JUCE)

# pffft library
add_library(pffft STATIC
    external/pffft/pffft.c
    external/pffft/pffft.h
)
target_include_directories(pffft PUBLIC external/pffft)
set_target_properties(pffft PROPERTIES POSITION_INDEPENDENT_CODE ON)
if(NOT MSVC)
    target_compile_options(pffft PRIVATE -fomit-frame-pointer)
endif()

# oscpack library
file(GLOB OSCPACK_SOURCES
    external/oscpack/ip/*.cpp
    external/oscpack/osc/*.cpp
)
if(WIN32)
    file(GLOB OSCPACK_PLATFORM_SOURCES external/oscpack/ip/win32/*.cpp)
else()
    file(GLOB OSCPACK_PLATFORM_SOURCES external/oscpack/ip/posix/*.cpp)
endif()
add_library(oscpack STATIC ${OSCPACK_SOURCES} ${OSCPACK_PLATFORM_SOURCES})
target_include_directories(oscpack PUBLIC external/oscpack)
set_target_properties(oscpack PROPERTIES POSITION_INDEPENDENT_CODE ON)
if(WIN32)
    target_link_libraries(oscpack PRIVATE ws2_32 winmm)
endif()

# Plugin target
juce_add_plugin(LuminaMix
    PLUGIN_MANUFACTURER_CODE Luma
    PLUGIN_CODE Lmix
    FORMATS VST3 AU Standalone
    PRODUCT_NAME "LuminaMix"
    COMPANY_NAME "LuminaMix"
    BUNDLE_ID "com.luminamix.plugin"
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT TRUE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD TRUE
    VST3_CATEGORIES "Analyzer" "Tools"
)

# Source files
target_sources(LuminaMix PRIVATE
    src/PluginProcessor.cpp
    src/PluginEditor.cpp
)

# Include directories
target_include_directories(LuminaMix PRIVATE
    src
    src/common
    src/analysis
    src/mood
    src/output
    src/routing
    src/ui
)

# Compile definitions
target_compile_definitions(LuminaMix PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0
)

# Link libraries
target_link_libraries(LuminaMix
    PRIVATE
        pffft
        oscpack
        juce::juce_audio_utils
        juce::juce_dsp
        juce::juce_opengl
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags
)

# Tests
option(BUILD_TESTS "Build test suite" ON)
if(BUILD_TESTS)
    enable_testing()
    add_subdirectory(tests)
endif()
