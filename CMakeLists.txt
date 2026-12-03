cmake_minimum_required(VERSION 3.22)

# MBStudio91 Tubi di Chiesa - organo a canne a modelli fisici, motore scritto da zero.
project(TubiDiChiesa VERSION 0.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)

if(APPLE)
    if(NOT CMAKE_OSX_ARCHITECTURES)
        set(CMAKE_OSX_ARCHITECTURES "x86_64;arm64" CACHE STRING "" FORCE)
    endif()
    if(NOT CMAKE_OSX_DEPLOYMENT_TARGET)
        set(CMAKE_OSX_DEPLOYMENT_TARGET "11.0" CACHE STRING "" FORCE)
    endif()
endif()

include(FetchContent)
set(JUCE_DIR "" CACHE PATH "Percorso di una copia locale di JUCE")
if(JUCE_DIR AND EXISTS "${JUCE_DIR}/CMakeLists.txt")
    add_subdirectory("${JUCE_DIR}" JUCE)
else()
    FetchContent_Declare(JUCE
        GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
        GIT_TAG 9.0.5
        GIT_SHALLOW TRUE)
    FetchContent_MakeAvailable(JUCE)
endif()

# Motore senza JUCE: serve anche allo strumento di prova
add_library(tdc_engine STATIC Source/Organ.cpp)
target_include_directories(tdc_engine PUBLIC Source)
target_compile_definitions(tdc_engine PUBLIC _USE_MATH_DEFINES)

add_executable(tdc_render tools/render.cpp)
target_link_libraries(tdc_render PRIVATE tdc_engine)

set(TDC_FORMATS VST3 Standalone)
if(APPLE)
    list(APPEND TDC_FORMATS AU)
endif()

juce_add_plugin(TubiDiChiesa
    COMPANY_NAME "MBStudio91"
    COMPANY_WEBSITE "https://mbstudio91.fun"
    BUNDLE_ID "fun.mbstudio91.tubidichiesa"
    PRODUCT_NAME "Tubi di Chiesa"
    VERSION ${PROJECT_VERSION}
    PLUGIN_MANUFACTURER_CODE Mbst
    PLUGIN_CODE Mtdc
    FORMATS ${TDC_FORMATS}
    IS_SYNTH TRUE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE
    VST3_CATEGORIES Instrument
    AU_MAIN_TYPE kAudioUnitType_MusicDevice
    HARDENED_RUNTIME_ENABLED TRUE
    ICON_BIG "${CMAKE_CURRENT_SOURCE_DIR}/Assets/brand/tubidichiesa_icon.png")

include(MBStudioUI/MBStudioUI.cmake)
mbstudio_ui_add(TubiDiChiesa)

# registro SoundFont: TinySoundFont (MIT) e stb_vorbis per i file SF3 (pubblico dominio / MIT)
set(TDC_SOURCES Source/PluginProcessor.cpp Source/PluginEditor.cpp Source/SoundFontLayer.cpp Source/TsfAccess.cpp)
set_source_files_properties(Source/TsfAccess.cpp PROPERTIES COMPILE_OPTIONS "$<IF:$<CXX_COMPILER_ID:MSVC>,/w,-w>")
target_sources(TubiDiChiesa PRIVATE ${TDC_SOURCES})
target_include_directories(TubiDiChiesa PRIVATE third_party/TinySoundFont third_party/stb_vorbis)

if(TARGET TubiDiChiesa_Standalone)
    target_sources(TubiDiChiesa_Standalone PRIVATE Source/StandaloneApp.cpp)
    target_compile_definitions(TubiDiChiesa_Standalone PRIVATE JUCE_USE_CUSTOM_PLUGIN_STANDALONE_APP=1)
endif()

target_compile_definitions(TubiDiChiesa PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_JACK=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0
    JUCE_REPORT_APP_USAGE=0)

target_link_libraries(TubiDiChiesa
    PRIVATE
        tdc_engine
        juce::juce_audio_utils
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags)

# Prova del pannello senza DAW (solo per lo sviluppo)
option(TDC_SNAPSHOT "Compila lo strumento di prova del pannello" OFF)
if(TDC_SNAPSHOT)
    juce_add_gui_app(TubiDiChiesaSnapshot PRODUCT_NAME "Tubi di Chiesa Snapshot")
    mbstudio_ui_add(TubiDiChiesaSnapshot)
    target_sources(TubiDiChiesaSnapshot PRIVATE tools/snapshot.cpp ${TDC_SOURCES})
    target_include_directories(TubiDiChiesaSnapshot PRIVATE third_party/TinySoundFont third_party/stb_vorbis)
    target_compile_definitions(TubiDiChiesaSnapshot PRIVATE JUCE_MODAL_LOOPS_PERMITTED=1 JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0
        JucePlugin_Name="Tubi di Chiesa" JucePlugin_IsSynth=1 JucePlugin_WantsMidiInput=1 JucePlugin_ProducesMidiOutput=0 JucePlugin_IsMidiEffect=0)
    target_link_libraries(TubiDiChiesaSnapshot PRIVATE tdc_engine juce::juce_audio_utils)
endif()
