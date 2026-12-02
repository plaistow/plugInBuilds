cmake_minimum_required(VERSION 3.22)

# macOS: universal build (Apple silicon + Intel). Windows: ignored.
if(APPLE)
    set(CMAKE_OSX_ARCHITECTURES "arm64;x86_64" CACHE STRING "" FORCE)
    set(CMAKE_OSX_DEPLOYMENT_TARGET "12.0" CACHE STRING "" FORCE)
endif()

project(VocoderGridSkinPlugins VERSION 0.10.0)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

include(FetchContent)
FetchContent_Declare(JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG 8.0.4
    GIT_SHALLOW ON)
FetchContent_MakeAvailable(JUCE)

# Pictures and fonts embedded in the plug-in as binary data (assets/):
#   knob_*.png         knob bodies (the pointer and ticks are drawn in code)
#   skin_chassis.jpg   metal case, screws, power lamp, dark rim of the panel
#   panel_overlay.png  scratches, chips and the dark inner edge, drawn over the panel
#   cyanotype_art.jpg  the picture behind the panel: swap this file (same name) and rebuild to change it
#   HandFontBold.ttf / HandFontMedium.ttf   your handwriting, two stroke weights
juce_add_binary_data(KnobAssets SOURCES
    assets/knob_chrome.png
    assets/knob_metal.png
    assets/knob_bakelite.png
    assets/knob_cream.png
    assets/knob_fluted.png
    assets/skin_chassis.jpg
    assets/panel_overlay.png
    assets/cyanotype_art.jpg
    assets/HandFontBold.ttf
    assets/HandFontMedium.ttf)

# One codebase, two plugins:
#   vocoderGrid Skin       - audio effect (sidechain carrier + built-in drone synth)
#   vocoderGrid Skin MIDI  - MIDI-controlled effect (same, plus the built-in synth plays MIDI notes)
# Formats: macOS = AU. Windows = AAX (Pro Tools) + VST3 (other DAWs).
# The MIDI version is AU-only: Pro Tools AAX effects cannot take MIDI input.
if(APPLE)
    set(PLUGIN_FORMATS AU)
    set(COPY_AFTER TRUE)
else()
    set(PLUGIN_FORMATS AAX VST3)
    set(COPY_AFTER FALSE)   # copying into Program Files needs admin; see WINDOWS_BUILD.md
endif()

function(add_vocoder target product code au_type midi)
    juce_add_plugin(${target}
        COMPANY_NAME "Personal"
        PLUGIN_MANUFACTURER_CODE Pers
        PLUGIN_CODE ${code}
        FORMATS ${PLUGIN_FORMATS}
        PRODUCT_NAME "${product}"
        AU_MAIN_TYPE ${au_type}
        AAX_CATEGORY Effect
        IS_SYNTH FALSE
        NEEDS_MIDI_INPUT ${midi}
        NEEDS_MIDI_OUTPUT FALSE
        COPY_PLUGIN_AFTER_BUILD ${COPY_AFTER})

    target_sources(${target} PRIVATE
        Source/PluginProcessor.cpp
        Source/PluginProcessor.h
        Source/PluginEditor.cpp
        Source/PluginEditor.h
        Source/KnobUI.h
        Source/HandFont.h
        Source/Look.h
        Source/Skin.h
        Source/StepGrid.h
        Source/Steps.h
        Source/Vocoder.h)

    target_compile_definitions(${target} PUBLIC
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
        JUCE_VST3_CAN_REPLACE_VST2=0)

    target_link_libraries(${target} PRIVATE
        KnobAssets
        juce::juce_audio_utils
        PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)
endfunction()

add_vocoder(VocoderGridSkin     "vocoderGrid Skin"      Vcsk kAudioUnitType_Effect      FALSE)
if(APPLE)
    add_vocoder(VocoderGridSkinMIDI "vocoderGrid Skin MIDI" Vcsm kAudioUnitType_MusicEffect TRUE)
endif()
