cmake_minimum_required(VERSION 3.22)
project(LPF_Migrations VERSION 0.1.2)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_OSX_DEPLOYMENT_TARGET "10.13" CACHE STRING "")

# JUCE: either point JUCE_DIR at a local checkout, or let CMake download it.
if(DEFINED JUCE_DIR AND EXISTS "${JUCE_DIR}/CMakeLists.txt")
    add_subdirectory(${JUCE_DIR} JUCE)
else()
    include(FetchContent)
    FetchContent_Declare(JUCE
        GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
        GIT_TAG 8.0.4
        GIT_SHALLOW TRUE)
    FetchContent_MakeAvailable(JUCE)
endif()

set(MIGR_DSP_SOURCES
    Source/Spatial.cpp)

set(MIGR_SOURCES
    ${MIGR_DSP_SOURCES}
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp)

# Formats: no AAX (would need Avid / PACE signing).
set(MIGR_FORMATS VST3 Standalone)
if(APPLE)
    list(APPEND MIGR_FORMATS AU)
endif()

juce_add_binary_data(MigrationsAssets SOURCES
    fonts/AtkinsonHyperlegible-Regular.ttf
    fonts/AtkinsonHyperlegible-Bold.ttf
    fonts/OpenDyslexic-Regular.otf
    fonts/OpenDyslexic-Bold.otf
    fonts/SpaceGrotesk-Bold.ttf)

juce_add_plugin(LPF_Migrations
    COMPANY_NAME "Life Pass Filter"
    COMPANY_WEBSITE "https://lifepassfilter.com"
    BUNDLE_ID "com.lifepassfilter.migrations"
    PLUGIN_MANUFACTURER_CODE Lpfx
    PLUGIN_CODE Mgr1
    PRODUCT_NAME "Migrations"
    FORMATS ${MIGR_FORMATS}
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE
    VST3_CATEGORIES Fx Spatial)

target_sources(LPF_Migrations PRIVATE ${MIGR_SOURCES})
target_include_directories(LPF_Migrations PRIVATE Source)
target_compile_definitions(LPF_Migrations PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0)
target_link_libraries(LPF_Migrations
    PRIVATE MigrationsAssets juce::juce_audio_utils juce::juce_dsp
    PUBLIC juce::juce_recommended_config_flags
           juce::juce_recommended_lto_flags
           juce::juce_recommended_warning_flags)

# Offline render test (no GUI): renders WAVs through the engine and checks them.
option(MIGR_BUILD_TESTS "Build offline render test" OFF)
if(MIGR_BUILD_TESTS)
    juce_add_console_app(MigrationsRenderTest PRODUCT_NAME "MigrationsRenderTest")
    target_sources(MigrationsRenderTest PRIVATE Tests/RenderTest.cpp ${MIGR_DSP_SOURCES})
    target_include_directories(MigrationsRenderTest PRIVATE Source)
    target_compile_definitions(MigrationsRenderTest PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0)
    target_link_libraries(MigrationsRenderTest PRIVATE juce::juce_audio_formats juce::juce_dsp
        PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_warning_flags)
    enable_testing()
    add_test(NAME render_checks COMMAND MigrationsRenderTest WORKING_DIRECTORY ${CMAKE_BINARY_DIR})
endif()

# Screenshot tool (no host needed): renders the editor views to PNG files.
option(MIGR_BUILD_SNAPSHOT "Build the editor screenshot tool" OFF)
if(MIGR_BUILD_SNAPSHOT)
    juce_add_console_app(MigrationsSnapshot PRODUCT_NAME "MigrationsSnapshot")
    target_sources(MigrationsSnapshot PRIVATE Tests/Snapshot.cpp ${MIGR_SOURCES})
    target_include_directories(MigrationsSnapshot PRIVATE Source)
    target_compile_definitions(MigrationsSnapshot PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_MODAL_LOOPS_PERMITTED=1
        JucePlugin_Name="Migrations" JucePlugin_VersionString="${PROJECT_VERSION}")
    target_link_libraries(MigrationsSnapshot PRIVATE MigrationsAssets juce::juce_audio_utils juce::juce_dsp
        PUBLIC juce::juce_recommended_config_flags)
endif()
