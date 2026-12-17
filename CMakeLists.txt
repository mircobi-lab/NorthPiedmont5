cmake_minimum_required(VERSION 3.22)

# MBStudio91 NorthPiedmont5 - sintetizzatore virtual analog ispirato al Nord Lead 4, motore scritto da zero.
project(NorthPiedmont5 VERSION 0.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)

if(APPLE)
    if(NOT CMAKE_OSX_ARCHITECTURES)
        set(CMAKE_OSX_ARCHITECTURES "x86_64;arm64" CACHE STRING "" FORCE)
    endif()
    if(NOT CMAKE_OSX_DEPLOYMENT_TARGET)
        set(CMAKE_OSX_DEPLOYMENT_TARGET "11.0" CACHE STRING "" FORCE)
    endif()
endif()

include(FetchContent)
set(JUCE_DIR "" CACHE PATH "Percorso di una copia locale di JUCE")
if(JUCE_DIR AND EXISTS "${JUCE_DIR}/CMakeLists.txt")
    add_subdirectory("${JUCE_DIR}" JUCE)
else()
    FetchContent_Declare(JUCE
        GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
        GIT_TAG 9.0.5
        GIT_SHALLOW TRUE)
    FetchContent_MakeAvailable(JUCE)
endif()

# Motore senza JUCE: serve anche allo strumento di prova
add_library(np5_engine STATIC Source/Engine.cpp Source/Nl4Import.cpp)
target_include_directories(np5_engine PUBLIC Source)
target_compile_definitions(np5_engine PUBLIC _USE_MATH_DEFINES)

add_executable(np5_render tools/render.cpp)
target_link_libraries(np5_render PRIVATE np5_engine)

set(NP_FORMATS VST3 Standalone)
if(APPLE)
    list(APPEND NP_FORMATS AU)
endif()

juce_add_plugin(NorthPiedmont5
    COMPANY_NAME "MBStudio91"
    COMPANY_WEBSITE "https://mbstudio91.fun"
    BUNDLE_ID "fun.mbstudio91.northpiedmont5"
    PRODUCT_NAME "NorthPiedmont5"
    VERSION ${PROJECT_VERSION}
    PLUGIN_MANUFACTURER_CODE Mbst
    PLUGIN_CODE Mnp5
    FORMATS ${NP_FORMATS}
    IS_SYNTH TRUE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE
    VST3_CATEGORIES Instrument Synth
    AU_MAIN_TYPE kAudioUnitType_MusicDevice
    HARDENED_RUNTIME_ENABLED TRUE
    ICON_BIG "${CMAKE_CURRENT_SOURCE_DIR}/Assets/brand/northpiedmont5_icon.png")

include(MBStudioUI/MBStudioUI.cmake)
mbstudio_ui_add(NorthPiedmont5)

set(NP_SOURCES Source/PluginProcessor.cpp Source/PluginEditor.cpp)
target_sources(NorthPiedmont5 PRIVATE ${NP_SOURCES})

target_compile_definitions(NorthPiedmont5 PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_JACK=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0
    JUCE_REPORT_APP_USAGE=0)

target_link_libraries(NorthPiedmont5
    PRIVATE
        np5_engine
        juce::juce_audio_utils
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags)

# Prova del pannello senza DAW (solo per lo sviluppo)
option(NP_SNAPSHOT "Compila lo strumento di prova del pannello" OFF)
if(NP_SNAPSHOT)
    juce_add_gui_app(NorthPiedmont5Snapshot PRODUCT_NAME "NorthPiedmont5 Snapshot")
    mbstudio_ui_add(NorthPiedmont5Snapshot)
    target_sources(NorthPiedmont5Snapshot PRIVATE tools/snapshot.cpp ${NP_SOURCES})
    target_compile_definitions(NorthPiedmont5Snapshot PRIVATE JUCE_MODAL_LOOPS_PERMITTED=1 JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0
        JucePlugin_Name="NorthPiedmont5" JucePlugin_Manufacturer="MBStudio91" JucePlugin_VersionString="0.1.0" JucePlugin_IsSynth=1 JucePlugin_WantsMidiInput=1 JucePlugin_ProducesMidiOutput=0 JucePlugin_IsMidiEffect=0)
    target_link_libraries(NorthPiedmont5Snapshot PRIVATE np5_engine juce::juce_audio_utils)
endif()
