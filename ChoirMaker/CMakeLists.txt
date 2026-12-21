cmake_minimum_required(VERSION 3.22)
project(ChoirMaker VERSION 2.0.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
# Статический рантайм: пользователю не нужен Visual C++ Redistributable
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
if(MSVC)
  add_compile_options(/utf-8)
endif()

option(CHOIR_BUILD_PLUGIN "Собирать VST3 (нужен JUCE)" ON)
option(CHOIR_BUILD_SNAPSHOT "Утилита проверки плагина и снимков интерфейса" OFF)

# DSP-ядро не зависит от JUCE
add_library(choir_dsp STATIC src/dsp/ChoirEngine.cpp)
target_include_directories(choir_dsp PUBLIC src/dsp)
set_target_properties(choir_dsp PROPERTIES POSITION_INDEPENDENT_CODE ON)

enable_testing()
add_executable(choir_tests tests/dsp_tests.cpp)
target_link_libraries(choir_tests PRIVATE choir_dsp)
add_test(NAME dsp COMMAND choir_tests)

if(CHOIR_BUILD_PLUGIN)
  if(DEFINED JUCE_DIR_LOCAL)
    add_subdirectory(${JUCE_DIR_LOCAL} juce EXCLUDE_FROM_ALL)
  else()
    include(FetchContent)
    FetchContent_Declare(JUCE GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
                         GIT_TAG 8.0.4 GIT_SHALLOW TRUE)
    FetchContent_MakeAvailable(JUCE)
  endif()

  juce_add_plugin(ChoirMaker
    PRODUCT_NAME "Choir Maker"
    COMPANY_NAME "ChoirMaker"
    PLUGIN_MANUFACTURER_CODE Chmk
    PLUGIN_CODE Chm2
    FORMATS VST3 Standalone
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT TRUE
    VST3_CATEGORIES Fx Modulation
    MICROPHONE_PERMISSION_ENABLED TRUE)

  target_sources(ChoirMaker PRIVATE src/plugin/PluginProcessor.cpp src/plugin/PluginEditor.cpp)
  target_compile_definitions(ChoirMaker PUBLIC
    JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0 JUCE_DISPLAY_SPLASH_SCREEN=0)
  target_link_libraries(ChoirMaker
    PRIVATE choir_dsp juce::juce_audio_utils
    PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_lto_flags)

  if(CHOIR_BUILD_SNAPSHOT)
    add_executable(choir_snapshot tests/snapshot.cpp)
    target_link_libraries(choir_snapshot PRIVATE ChoirMaker choir_dsp juce::juce_audio_utils)
    target_include_directories(choir_snapshot PRIVATE $<TARGET_PROPERTY:ChoirMaker,INCLUDE_DIRECTORIES>)
    target_compile_definitions(choir_snapshot PRIVATE $<TARGET_PROPERTY:ChoirMaker,COMPILE_DEFINITIONS>)
  endif()
endif()
