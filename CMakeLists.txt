cmake_minimum_required(VERSION 3.22)
project(AshkarSubGlue VERSION 1.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

include(FetchContent)
FetchContent_Declare(
    JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG 8.0.4
)
FetchContent_MakeAvailable(JUCE)

juce_add_plugin(AshkarSubGlue
    COMPANY_NAME "Ashkar Audio"
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD TRUE
    PLUGIN_MANUFACTURER_CODE Ashk
    PLUGIN_CODE Asg1
    FORMATS VST3 Standalone
    PRODUCT_NAME "ASHKAR SUB-GLUE"
)

target_sources(AshkarSubGlue
    PRIVATE
        Source/PluginProcessor.cpp
        Source/PluginProcessor.h
        Source/PluginEditor.cpp
        Source/PluginEditor.h
        Source/DSP/KickDetector.h
        Source/DSP/SidechainDucker.h
        Source/DSP/DynamicFrequencyDucker.h
        Source/DSP/PhaseAligner.h
        Source/DSP/BassEnhancer.h
        Source/DSP/SignalAnalyzer.h
        Source/Presets/PresetManager.h
        Source/UI/AshkarLookAndFeel.h
)

target_compile_definitions(AshkarSubGlue
    PUBLIC
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
        JUCE_VST3_CAN_REPLACE_VST2=0
)

target_link_libraries(AshkarSubGlue
    PRIVATE
        juce::juce_audio_utils
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags
)
