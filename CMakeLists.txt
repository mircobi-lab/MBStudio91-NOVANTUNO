cmake_minimum_required(VERSION 3.22)

# MBStudio91 NOVANTUNO - synth ibrido: VCO analogici (da MuMU), FM a 4 operatori (da OTTO),
# chorus (da Giovane6) e carattere 91. VST3 / AU / Standalone. Motore scritto da zero.
project(NOVANTUNO VERSION 0.4.0 LANGUAGES C CXX)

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

# Motore senza JUCE: serve anche agli strumenti di prova
add_library(novantuno_engine STATIC Source/Engine.cpp Source/Imitator.cpp Source/Scena.cpp)
find_package(Threads REQUIRED)
target_link_libraries(novantuno_engine PUBLIC Threads::Threads)
target_include_directories(novantuno_engine PUBLIC Source)
target_compile_definitions(novantuno_engine PUBLIC _USE_MATH_DEFINES)

add_executable(novantuno_render tools/render.cpp)
target_link_libraries(novantuno_render PRIVATE novantuno_engine)
add_executable(novantuno_test tools/test.cpp)
add_executable(novantuno_imitate tools/imitate.cpp)
target_link_libraries(novantuno_imitate PRIVATE novantuno_engine)
target_link_libraries(novantuno_test PRIVATE novantuno_engine)

option(NOVANTUNO_ONLY_ENGINE "Compila solo il motore e le prove, senza JUCE" OFF)
if(NOVANTUNO_ONLY_ENGINE)
    return()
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

set(NOVANTUNO_FORMATS VST3 Standalone)
if(APPLE)
    list(APPEND NOVANTUNO_FORMATS AU)
endif()

juce_add_plugin(NOVANTUNO
    COMPANY_NAME "MBStudio91"
    COMPANY_WEBSITE "https://mbstudio91.fun"
    BUNDLE_ID "fun.mbstudio91.novantuno"
    PRODUCT_NAME "MBStudio91 NOVANTUNO"
    VERSION ${PROJECT_VERSION}
    PLUGIN_MANUFACTURER_CODE Mbst
    PLUGIN_CODE Mn91
    FORMATS ${NOVANTUNO_FORMATS}
    IS_SYNTH TRUE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE
    VST3_CATEGORIES Instrument Synth
    AU_MAIN_TYPE kAudioUnitType_MusicDevice
    HARDENED_RUNTIME_ENABLED TRUE
    ICON_BIG "${CMAKE_CURRENT_SOURCE_DIR}/Assets/brand/novantuno_icon.png")

include(MBStudioUI/MBStudioUI.cmake)
mbstudio_ui_add(NOVANTUNO)

target_sources(NOVANTUNO PRIVATE Source/Params.cpp Source/PluginProcessor.cpp Source/PluginEditor.cpp Source/ImitatorPanel.cpp Source/ScenaPanel.cpp)

if(TARGET NOVANTUNO_Standalone)
    target_sources(NOVANTUNO_Standalone PRIVATE Source/StandaloneApp.cpp)
    target_compile_definitions(NOVANTUNO_Standalone PRIVATE JUCE_USE_CUSTOM_PLUGIN_STANDALONE_APP=1)
endif()

target_compile_definitions(NOVANTUNO PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_JACK=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0
    JUCE_REPORT_APP_USAGE=0)

target_link_libraries(NOVANTUNO
    PRIVATE
        novantuno_engine
        juce::juce_audio_utils
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags)
