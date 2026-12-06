cmake_minimum_required(VERSION 3.22)
project(GreenViewPlugins VERSION 1.0.0)

include(FetchContent)
FetchContent_Declare(JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG 8.0.4
    GIT_SHALLOW TRUE)
FetchContent_MakeAvailable(JUCE)

# logo embutido nos plugins
juce_add_binary_data(GvAssets SOURCES
    Assets/logo.png
    Assets/fonts/Sora_500Medium.ttf
    Assets/fonts/Sora_600SemiBold.ttf
    Assets/fonts/Syncopate_700Bold.ttf)

# ---------------- Gv Tune ----------------
juce_add_plugin(GvTune
    COMPANY_NAME "Green View Records"
    PLUGIN_MANUFACTURER_CODE Gvrc
    PLUGIN_CODE Gvtn
    FORMATS VST3
    PRODUCT_NAME "Gv Tune"
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT FALSE
    VST3_CATEGORIES Fx
    COPY_PLUGIN_AFTER_BUILD FALSE)

target_sources(GvTune PRIVATE Source/GvTune/GvProcessor.cpp)

# ---------------- BigD Choir ----------------
juce_add_plugin(BigDChoir
    COMPANY_NAME "Green View Records"
    PLUGIN_MANUFACTURER_CODE Gvrc
    PLUGIN_CODE Bdch
    FORMATS VST3
    PRODUCT_NAME "BigD Choir"
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    VST3_CATEGORIES Fx
    COPY_PLUGIN_AFTER_BUILD FALSE)

target_sources(BigDChoir PRIVATE Source/BigDChoir/BigDProcessor.cpp)

foreach(plugin GvTune BigDChoir)
    target_compile_definitions(${plugin} PUBLIC
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
        JUCE_VST3_CAN_REPLACE_VST2=0)

    target_link_libraries(${plugin}
        PRIVATE
            GvAssets
            juce::juce_audio_utils
        PUBLIC
            juce::juce_recommended_config_flags
            juce::juce_recommended_warning_flags)
endforeach()
