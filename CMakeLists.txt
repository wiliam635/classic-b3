cmake_minimum_required(VERSION 3.22)
set(CMAKE_OSX_DEPLOYMENT_TARGET "11.0" CACHE STRING "Minimum macOS")
project(ClassicB3 VERSION 1.0.0 LANGUAGES C CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
if(MSVC)
    add_compile_options(/utf-8)   # the sources contain UTF-8 text
endif()

include(FetchContent)
FetchContent_Declare(JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG 9.0.0
    GIT_SHALLOW TRUE)
FetchContent_MakeAvailable(JUCE)

set(B3_FORMATS Standalone VST3)
if(APPLE)
    list(APPEND B3_FORMATS AU)
endif()

juce_add_plugin(ClassicB3
    PRODUCT_NAME "Classic B3"
    COMPANY_NAME "Classic Keys"
    BUNDLE_ID com.classickeys.classicb3
    PLUGIN_MANUFACTURER_CODE Ckys
    PLUGIN_CODE Cb3o
    FORMATS ${B3_FORMATS}
    IS_SYNTH TRUE
    NEEDS_MIDI_INPUT TRUE
    VST3_CATEGORIES Instrument
    AU_MAIN_TYPE kAudioUnitType_MusicDevice
    COPY_PLUGIN_AFTER_BUILD FALSE)

target_sources(ClassicB3 PRIVATE Source/OrganEngine.cpp Source/PluginProcessor.cpp Source/PluginEditor.cpp)
target_compile_definitions(ClassicB3 PUBLIC
    JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0)
target_link_libraries(ClassicB3
    PRIVATE juce::juce_audio_utils juce::juce_dsp juce::juce_data_structures
    PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_warning_flags)

include(CTest)
if(BUILD_TESTING)
    juce_add_console_app(ClassicB3Tests PRODUCT_NAME "ClassicB3Tests")
    target_sources(ClassicB3Tests PRIVATE tests/EngineTests.cpp)
    target_include_directories(ClassicB3Tests PRIVATE Source
        $<TARGET_PROPERTY:ClassicB3,INCLUDE_DIRECTORIES>)
    target_compile_definitions(ClassicB3Tests PRIVATE
        $<TARGET_PROPERTY:ClassicB3,COMPILE_DEFINITIONS>)
    target_link_libraries(ClassicB3Tests PRIVATE ClassicB3)
    add_test(NAME engine COMMAND ClassicB3Tests)
endif()
