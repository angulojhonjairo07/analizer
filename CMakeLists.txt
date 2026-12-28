cmake_minimum_required(VERSION 3.22)
project(DJJhoonAudioAnalyzerPro VERSION 0.1.0 LANGUAGES C CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

include(FetchContent)
FetchContent_Declare(JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG 8.0.4
    GIT_SHALLOW TRUE)
FetchContent_MakeAvailable(JUCE)

juce_add_plugin(Analyzer
    PRODUCT_NAME "DJ JHOON AUDIO ANALYZER PRO"
    COMPANY_NAME "DJ JHOON"
    PLUGIN_MANUFACTURER_CODE Djjh
    PLUGIN_CODE Djaa
    FORMATS VST3 Standalone
    VST3_CATEGORIES Fx Analyzer
    MICROPHONE_PERMISSION_ENABLED TRUE)

target_sources(Analyzer PRIVATE Source/PluginProcessor.cpp Source/PluginEditor.cpp)
target_compile_definitions(Analyzer PUBLIC
    JUCE_USE_MP3AUDIOFORMAT=1 JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0)
target_link_libraries(Analyzer
    PRIVATE juce::juce_audio_utils
    PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_warning_flags)
if(MSVC)
    target_compile_options(Analyzer PUBLIC /utf-8)
endif()
