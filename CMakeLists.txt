cmake_minimum_required(VERSION 3.22)

project(LoxStudio VERSION 0.2.2 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

if (MSVC)
    add_compile_options(/MP)
endif()

include(FetchContent)

FetchContent_Declare(JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG        7.0.12
    GIT_SHALLOW    TRUE)

FetchContent_MakeAvailable(JUCE)

set(LOX_CORE_SOURCES
    Source/Core/ProjectModel.cpp
    Source/Audio/AudioFileCache.cpp
    Source/Audio/Synth.cpp
    Source/Audio/AudioEngine.cpp)

set(LOX_DEFINITIONS
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_DISPLAY_SPLASH_SCREEN=0
    JUCE_REPORT_APP_USAGE=0)

# ---------------------------------------------------------------------------
# The application
# ---------------------------------------------------------------------------
juce_add_gui_app(LoxStudio
    PRODUCT_NAME    "Lox Studio"
    COMPANY_NAME    "Lox Audio"
    BUNDLE_ID       "com.loxaudio.loxstudio"
    VERSION         ${PROJECT_VERSION})

target_sources(LoxStudio PRIVATE
    Source/Main.cpp
    Source/MainComponent.cpp
    Source/App/SelfTest.cpp
    Source/UI/LoxLookAndFeel.cpp
    Source/UI/Toolbar.cpp
    Source/UI/BrowserPanel.cpp
    Source/UI/PlaylistPanel.cpp
    Source/UI/MixerPanel.cpp
    Source/UI/MeterComponent.cpp
    Source/UI/Dialogs.cpp
    Source/UI/ChannelRackPanel.cpp
    Source/UI/PianoRollPanel.cpp
    ${LOX_CORE_SOURCES})

target_compile_definitions(LoxStudio PRIVATE
    ${LOX_DEFINITIONS}
    JUCE_APPLICATION_NAME_STRING="$<TARGET_PROPERTY:LoxStudio,JUCE_PRODUCT_NAME>"
    JUCE_APPLICATION_VERSION_STRING="$<TARGET_PROPERTY:LoxStudio,JUCE_VERSION>")

target_include_directories(LoxStudio PRIVATE Source)

target_link_libraries(LoxStudio PRIVATE
    juce::juce_audio_utils
    juce::juce_audio_devices
    juce::juce_audio_formats
    juce::juce_gui_extra
    juce::juce_recommended_config_flags)

# ---------------------------------------------------------------------------
# Headless engine / project tests (no GUI, no audio device)
# ---------------------------------------------------------------------------
juce_add_console_app(LoxEngineTests PRODUCT_NAME "LoxEngineTests")

target_sources(LoxEngineTests PRIVATE
    tests/engine_tests.cpp
    ${LOX_CORE_SOURCES})

target_compile_definitions(LoxEngineTests PRIVATE ${LOX_DEFINITIONS})
target_include_directories(LoxEngineTests PRIVATE Source)

target_link_libraries(LoxEngineTests PRIVATE
    juce::juce_audio_formats
    juce::juce_audio_basics
    juce::juce_events
    juce::juce_core
    juce::juce_recommended_config_flags)
