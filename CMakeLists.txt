cmake_minimum_required(VERSION 3.22)
project(TapeRecorder VERSION 0.1.0)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

include(FetchContent)
FetchContent_Declare(JUCE GIT_REPOSITORY https://github.com/juce-framework/JUCE.git GIT_TAG 8.0.6 GIT_SHALLOW TRUE)
FetchContent_MakeAvailable(JUCE)

juce_add_binary_data(TapeResources SOURCES Resources/Carlito-Bold.ttf)

juce_add_plugin(TapeRecorder
    COMPANY_NAME "HobbyAudio"
    PLUGIN_MANUFACTURER_CODE Hobb
    PLUGIN_CODE Tprc
    FORMATS AU VST3 Standalone
    PRODUCT_NAME "Tape Recorder"
    AU_MAIN_TYPE kAudioUnitType_Effect
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE)

target_sources(TapeRecorder PRIVATE
    Source/PluginProcessor.cpp
    Source/RecorderEngine.cpp
    Source/TapeView.cpp
    Source/HobbyStyle.cpp)

target_compile_definitions(TapeRecorder PUBLIC
    JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0)

target_link_libraries(TapeRecorder PRIVATE
    TapeResources
    juce::juce_audio_utils
    juce::juce_audio_processors
    juce::juce_gui_basics
    PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_warning_flags)
