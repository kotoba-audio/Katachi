cmake_minimum_required(VERSION 3.25)

project(Katachi VERSION 1.0.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

if(APPLE)
    set(CMAKE_OSX_DEPLOYMENT_TARGET "10.13" CACHE STRING "Minimum macOS version")
endif()

option(KATACHI_BUILD_TESTS "Build the unit tests and the UI snapshot tool" ON)
option(KATACHI_WERROR "Treat warnings in Katachi's own sources as errors" OFF)

include(cmake/Dependencies.cmake)

# ---------------------------------------------------------------------------------------------
# Kotoba Audio design system (JUCE module kotoba_ui + embedded Unageo / JetBrains Mono / Kotoba Kana).
# Uses the sibling checkout ../DesignSystem when present, otherwise fetches it.
set(KOTOBA_DESIGN_SYSTEM_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../DesignSystem" CACHE PATH "Kotoba Audio design system")
if(NOT EXISTS "${KOTOBA_DESIGN_SYSTEM_DIR}/juce/KotobaUI.cmake")
    include(FetchContent)
    FetchContent_Declare(KotobaDesignSystem GIT_REPOSITORY https://github.com/kotoba-audio/DesignSystem.git GIT_TAG main GIT_SHALLOW TRUE)
    FetchContent_MakeAvailable(KotobaDesignSystem)
    set(KOTOBA_DESIGN_SYSTEM_DIR "${kotobadesignsystem_SOURCE_DIR}")
endif()
include("${KOTOBA_DESIGN_SYSTEM_DIR}/juce/KotobaUI.cmake")

# ---------------------------------------------------------------------------------------------
# KatachiCore: every DSP / state / UI source, compiled into each consumer (plug-in, tests,
# snapshot tool) so that each binary gets exactly one copy of the JUCE modules.
file(GLOB_RECURSE KATACHI_SOURCES CONFIGURE_DEPENDS
    ${CMAKE_CURRENT_SOURCE_DIR}/Source/*.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/Source/*.h)

set(KATACHI_WARNING_FLAGS "")
if(MSVC)
    set(KATACHI_WARNING_FLAGS /W4)
else()
    set(KATACHI_WARNING_FLAGS -Wall -Wextra -Wshadow)
    if(KATACHI_WERROR)
        list(APPEND KATACHI_WARNING_FLAGS -Werror)
    endif()
endif()
# Only our own translation units get the strict flags: JUCE's module sources keep their own settings.
set_source_files_properties(${KATACHI_SOURCES} PROPERTIES COMPILE_OPTIONS "${KATACHI_WARNING_FLAGS}")

add_library(KatachiCore INTERFACE)
target_sources(KatachiCore INTERFACE ${KATACHI_SOURCES})
target_include_directories(KatachiCore INTERFACE ${CMAKE_CURRENT_SOURCE_DIR}/Source)
target_compile_definitions(KatachiCore INTERFACE
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0
    JUCE_REPORT_APP_USAGE=0
    JUCE_MODAL_LOOPS_PERMITTED=0
    JUCE_SILENCE_XCODE_15_LINKER_WARNING=1
    KATACHI_VERSION_STRING="${PROJECT_VERSION}")
target_link_libraries(KatachiCore INTERFACE
    juce::juce_audio_utils
    juce::juce_audio_processors
    juce::juce_dsp
    juce::juce_recommended_config_flags)

# ---------------------------------------------------------------------------------------------
set(KATACHI_FORMATS VST3 Standalone)
if(APPLE)
    list(APPEND KATACHI_FORMATS AU)
endif()

juce_add_plugin(Katachi
    PRODUCT_NAME "Katachi"
    COMPANY_NAME "Kotoba Audio"
    COMPANY_WEBSITE "https://github.com/kotoba-audio"
    BUNDLE_ID "com.kotobaaudio.katachi"
    PLUGIN_MANUFACTURER_CODE Ktba
    PLUGIN_CODE Ktch
    FORMATS ${KATACHI_FORMATS}
    DESCRIPTION "Parametric EQ"
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS TRUE
    COPY_PLUGIN_AFTER_BUILD FALSE
    VST3_CATEGORIES Fx EQ
    AU_MAIN_TYPE kAudioUnitType_Effect
    MICROPHONE_PERMISSION_ENABLED TRUE)

target_link_libraries(Katachi PRIVATE
    KatachiCore
    juce::juce_recommended_lto_flags)
# KatachiCore's UI sources need the design system in every consumer (plug-in, tests, snapshot tool).
kotoba_ui_add_to(Katachi)

# GCC: let LTO use the jobserver / all cores (and not print the "serial compilation" notice).
if(CMAKE_CXX_COMPILER_ID STREQUAL "GNU")
    foreach(target Katachi Katachi_VST3 Katachi_Standalone)
        if(TARGET ${target})
            target_link_options(${target} PRIVATE -flto=auto)
        endif()
    endforeach()
endif()

if(KATACHI_BUILD_TESTS)
    enable_testing()
    include(tests/Tests.cmake)
endif()
