cmake_minimum_required(VERSION 3.22)

project(ApexLimiter VERSION 1.0.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)

# Fetch JUCE 8
include(FetchContent)
FetchContent_Declare(
    JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG        8.0.4
    GIT_SHALLOW    TRUE
)
FetchContent_MakeAvailable(JUCE)

juce_add_plugin(ApexLimiter
    COMPANY_NAME "ManuelCamargoAudio"
    PLUGIN_MANUFACTURER_CODE McAu
    PLUGIN_CODE ApxL
    FORMATS VST3 Standalone
    PRODUCT_NAME "Apex Limiter"
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE
    VST3_CATEGORIES "Fx|Dynamics|Mastering"
)

target_sources(ApexLimiter
    PRIVATE
        Source/PluginProcessor.cpp
        Source/PluginProcessor.h
        Source/PluginEditor.cpp
        Source/PluginEditor.h
        Source/DSP/CircularBuffer.h
        Source/DSP/LimiterEngine.h
        Source/DSP/LufsMeter.h
        Source/DSP/AutoPreset.h
        Source/UI/LookAndFeel.h
        Source/UI/LevelMeter.h
        Source/UI/LufsPanel.h
        Source/UI/AutoPanel.h
)

target_compile_definitions(ApexLimiter
    PUBLIC
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
        JUCE_VST3_CAN_REPLACE_VST2=0
        JUCE_DISPLAY_SPLASH_SCREEN=0
)

target_link_libraries(ApexLimiter
    PRIVATE
        juce::juce_audio_utils
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags
)

# Standalone DSP Unit Tests
option(BUILD_TESTS "Build DSP unit tests" ON)
if(BUILD_TESTS)
    enable_testing()
    add_executable(ApexLimiterTests Tests/DspTests.cpp)
    target_include_directories(ApexLimiterTests PRIVATE Source)
    add_test(NAME DspTests COMMAND ApexLimiterTests)
endif()
