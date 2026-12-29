cmake_minimum_required(VERSION 3.22)
project(ModeTackVUAmbar VERSION 1.0.0 LANGUAGES C CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

# Use -DJUCE_PATH=... for a local copy, otherwise JUCE is downloaded.
if(JUCE_PATH)
    add_subdirectory(${JUCE_PATH} JUCE)
else()
    include(FetchContent)
    FetchContent_Declare(JUCE GIT_REPOSITORY https://github.com/juce-framework/JUCE.git GIT_TAG 8.0.4 GIT_SHALLOW TRUE)
    FetchContent_MakeAvailable(JUCE)
endif()

set(FORMATS VST3 Standalone)
if(APPLE)
    list(APPEND FORMATS AU)
endif()

juce_add_plugin(Ambar
    COMPANY_NAME "ModeTack Audio"
    PLUGIN_MANUFACTURER_CODE Mtck
    PLUGIN_CODE Ambr
    FORMATS ${FORMATS}
    VST3_CATEGORIES Fx Dynamics
    PRODUCT_NAME "ModeTackVU Ambar")

target_sources(Ambar PRIVATE Source/PluginProcessor.cpp Source/PluginEditor.cpp)
target_compile_definitions(Ambar PUBLIC JUCE_MODAL_LOOPS_PERMITTED=1 JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0 JUCE_DISPLAY_SPLASH_SCREEN=0)
target_link_libraries(Ambar PRIVATE juce::juce_audio_utils juce::juce_dsp
    PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_warning_flags)

option(AMBAR_TESTS "Build DSP tests and UI snapshot" OFF)
if(AMBAR_TESTS)
    add_executable(AmbarTests Tests/Tests.cpp)
    target_include_directories(AmbarTests PRIVATE Source $<TARGET_PROPERTY:Ambar,INCLUDE_DIRECTORIES>)
    target_compile_definitions(AmbarTests PRIVATE $<TARGET_PROPERTY:Ambar,COMPILE_DEFINITIONS>)
    target_link_libraries(AmbarTests PRIVATE Ambar)
endif()
