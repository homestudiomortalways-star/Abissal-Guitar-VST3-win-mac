cmake_minimum_required(VERSION 3.22)
project(Abissal VERSION 1.0.0 LANGUAGES C CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_OSX_DEPLOYMENT_TARGET "10.13" CACHE STRING "")
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

# Usa a pasta JUCE local, se existir; senao baixa do GitHub.
if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/JUCE/CMakeLists.txt")
  add_subdirectory(JUCE)
else()
  include(FetchContent)
  FetchContent_Declare(juce GIT_REPOSITORY https://github.com/juce-framework/JUCE.git GIT_TAG 8.0.9 GIT_SHALLOW ON)
  FetchContent_MakeAvailable(juce)
endif()

set(FORMATS VST3 Standalone)
if(APPLE)
  list(APPEND FORMATS AU)
endif()

juce_add_plugin(Abissal
  PRODUCT_NAME "Abissal"
  COMPANY_NAME "Abissal Audio"
  PLUGIN_MANUFACTURER_CODE Abis
  PLUGIN_CODE Abs1
  FORMATS ${FORMATS}
  MICROPHONE_PERMISSION_ENABLED TRUE
  MICROPHONE_PERMISSION_TEXT "Abissal precisa da entrada de audio para processar a guitarra."
  VST3_CATEGORIES Fx Distortion)

target_sources(Abissal PRIVATE Source/Processor.cpp Source/Editor.cpp)
target_compile_definitions(Abissal PUBLIC JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0
  JUCE_VST3_CAN_REPLACE_VST2=0 JUCE_DISPLAY_SPLASH_SCREEN=0)
target_link_libraries(Abissal
  PRIVATE juce::juce_audio_utils juce::juce_dsp
  PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_lto_flags juce::juce_recommended_warning_flags)

option(ABISSAL_TESTS "Compila o renderizador de teste" OFF)
if(ABISSAL_TESTS)
  add_executable(render Test/render.cpp)
  target_link_libraries(render PRIVATE Abissal)
  target_include_directories(render PRIVATE Source $<TARGET_PROPERTY:Abissal,INCLUDE_DIRECTORIES>)
  target_compile_definitions(render PRIVATE $<TARGET_PROPERTY:Abissal,COMPILE_DEFINITIONS>)
endif()
