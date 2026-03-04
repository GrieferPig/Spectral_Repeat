cmake_minimum_required(VERSION 3.22)

project(SpectralRepeat VERSION 1.0.0)

if(NOT DEFINED ENV{JUCE_SRC})
    message(WARNING "JUCE_SRC is not set in the system environment.")
endif()

add_subdirectory($ENV{JUCE_SRC} JUCE_build)

juce_add_plugin(SpectralRepeat
    COMPANY_NAME "Silvery SKY"
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE
    PLUGIN_MANUFACTURER_CODE SpFx
    PLUGIN_CODE Srpt
    FORMATS VST3 Standalone
    PRODUCT_NAME "Spectral Repeat")

target_sources(SpectralRepeat
    PRIVATE
        src/PluginProcessor.cpp
        src/PluginProcessor.h
        src/PluginEditor.cpp
        src/PluginEditor.h
        src/SpectralEngine.cpp
        src/SpectralEngine.h
        src/STFTProcessor.cpp
        src/STFTProcessor.h
        src/SpectralMode.cpp
        src/SpectralMode.h
        src/SpectralUtils.cpp
        src/SpectralUtils.h
        src/VocalMode.cpp
        src/VocalMode.h
        src/TransientMode.cpp
        src/TransientMode.h
        src/BasicMode.cpp
        src/BasicMode.h
        src/CustomLookAndFeel.h)

target_compile_definitions(SpectralRepeat
    PUBLIC
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
        JUCE_VST3_CAN_REPLACE_VST2=0
        JUCE_DISPLAY_SPLASH_SCREEN=0)

target_link_libraries(SpectralRepeat
    PRIVATE
        juce::juce_audio_utils
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)
