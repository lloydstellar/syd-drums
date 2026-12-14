cmake_minimum_required(VERSION 3.25)

# before project(), so the compiler flags pick it up (as in Thrift Store FM)
if(APPLE)
    set(CMAKE_OSX_DEPLOYMENT_TARGET "11.0" CACHE STRING "Minimum macOS version")
endif()

project(SydDrums VERSION 0.10.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Release)
endif()

option(SYD_BUILD_TESTS "Build the unit tests and syd-render" ON)

# The engine: plain C++20, no JUCE. Runs at the original rate in integer arithmetic.
add_library(syd_core STATIC
    src/core/Click.cpp
    src/core/MasterFx.cpp
    src/core/Echo.cpp
    src/core/Engine.cpp
    src/core/Noise.cpp
    src/core/Output.cpp
    src/core/Params.cpp
    src/core/Program.cpp
    src/core/Tables.cpp
    src/core/Tail.cpp
    src/core/Tone.cpp
    src/core/ToneAnalog.cpp
    src/core/ToneCymbal.cpp
    src/core/ToneFm.cpp
    src/core/TonePartials.cpp
    src/core/ToneTables.cpp
    src/core/ToneTRing.cpp)
target_include_directories(syd_core PUBLIC src/core)
if(MSVC)
    target_compile_options(syd_core PRIVATE /W3)
else()
    target_compile_options(syd_core PRIVATE -Wall -Wextra)
endif()

if(SYD_BUILD_TESTS)
    enable_testing()

    add_executable(syd-render
        src/tools/syd-render/main.cpp
        src/tools/syd-render/WavWriter.cpp)
    target_link_libraries(syd-render PRIVATE syd_core)

    add_executable(syd_tests
        tests/test_main.cpp
        tests/test_masterfx.cpp
        tests/test_fixed.cpp
        tests/test_noise.cpp
        tests/test_program.cpp
        tests/test_tail.cpp
        tests/test_tone.cpp
        tests/test_voice.cpp)
    target_link_libraries(syd_tests PRIVATE syd_core)
    add_test(NAME core COMMAND syd_tests)
endif()

# ---- Resampler and plugin shell (PLAN phase 3 item 5 and phase 4) ----------------------------

# Engine rate to host rate (effects-and-output.md 9). Plain C++, part of the core.
target_sources(syd_core PRIVATE src/core/Resampler.cpp)

if(SYD_BUILD_TESTS)
    add_executable(syd-resampler-check src/tools/syd-resampler-check/main.cpp)
    target_link_libraries(syd-resampler-check PRIVATE syd_core)
    add_test(NAME resampler COMMAND syd-resampler-check)
endif()

# Off by default for now so core-only builds stay fast; scripts/build-windows.ps1 and the build
# notes in CLAUDE.md switch it on.
option(SYD_BUILD_PLUGIN "Build the JUCE plugins Syd Drums and Syd Drums Single" OFF)

if(SYD_BUILD_PLUGIN)
    include(FetchContent)
    FetchContent_Declare(juce
        GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
        GIT_TAG 9.0.6
        GIT_SHALLOW ON)
    FetchContent_MakeAvailable(juce)

    # update check, shared by all Lloyd Stellar plug-ins (MIT, decision 6)
    FetchContent_Declare(lloydstellar_update_check
        GIT_REPOSITORY https://github.com/lloydstellar/update-check.git
        GIT_TAG v1.0.0
        GIT_SHALLOW ON)
    FetchContent_MakeAvailable(lloydstellar_update_check)

    set(SYD_FORMATS VST3 Standalone)
    if(APPLE)
        list(APPEND SYD_FORMATS AU)
    elseif(UNIX)
        list(APPEND SYD_FORMATS LV2)
    endif()

    set(SYD_PLUGIN_SOURCES
        src/plugin/EngineBridge.cpp
        src/plugin/HitLevels.cpp
        src/plugin/Kit.cpp
        src/plugin/ParamSpec.cpp
        src/plugin/PluginEditor.cpp
        src/plugin/PluginProcessor.cpp
        src/plugin/Presets.cpp
        src/plugin/Randomizer.cpp
        src/plugin/UserBank.cpp
        src/plugin/ui/Browser.cpp
        src/plugin/ui/Controls.cpp
        src/plugin/ui/Drawings.cpp
        src/plugin/ui/Pages.cpp
        src/plugin/ui/Theme.cpp
        src/plugin/ui/UiText.cpp)

    # Built-in presets (decision 13, docs/presets.md), generated in the research repository.
    # Each bank is one file; leaving a file out here removes that bank from the plugins.
    juce_add_binary_data(syd_preset_data SOURCES
        src/plugin/presets/factory.json
        src/plugin/presets/techno-electro.json
        src/plugin/presets/channels.json
        src/plugin/presets/sounds.json)
    set_target_properties(syd_preset_data PROPERTIES POSITION_INDEPENDENT_CODE ON)

    # Interface fonts (SIL Open Font License, THIRD-PARTY-NOTICES.txt) and the logo (decision 9).
    juce_add_binary_data(syd_ui_data NAMESPACE SydUiData HEADER_NAME SydUiData.h SOURCES
        assets/fonts/Michroma-Regular.ttf
        assets/fonts/BarlowCondensed-Medium.ttf
        assets/fonts/BarlowCondensed-SemiBold.ttf
        assets/brand/syd-drums-logo.png)
    set_target_properties(syd_ui_data PROPERTIES POSITION_INDEPENDENT_CODE ON)

    # One code base, two plugins (decision 17). SINGLE selects SYD_SINGLE in the sources.
    function(syd_add_plugin target)
        cmake_parse_arguments(ARG "" "PRODUCT_NAME;PLUGIN_CODE;BUNDLE_ID;LV2URI;SINGLE" "" ${ARGN})
        juce_add_plugin(${target}
            COMPANY_NAME "Lloyd Stellar"
            COMPANY_WEBSITE "https://lloydstellar.nl"
            BUNDLE_ID ${ARG_BUNDLE_ID}
            PRODUCT_NAME "${ARG_PRODUCT_NAME}"
            PLUGIN_MANUFACTURER_CODE Lstl
            PLUGIN_CODE ${ARG_PLUGIN_CODE}
            IS_SYNTH TRUE
            NEEDS_MIDI_INPUT TRUE
            NEEDS_MIDI_OUTPUT FALSE
            IS_MIDI_EFFECT FALSE
            EDITOR_WANTS_KEYBOARD_FOCUS FALSE
            COPY_PLUGIN_AFTER_BUILD FALSE
            NEEDS_CURL TRUE # https on Linux, for the update check
            VST3_CATEGORIES Instrument Drum
            AU_MAIN_TYPE kAudioUnitType_MusicDevice
            LV2URI "${ARG_LV2URI}"
            FORMATS ${SYD_FORMATS})
        target_sources(${target} PRIVATE ${SYD_PLUGIN_SOURCES})
        target_include_directories(${target} PRIVATE src/plugin)
        lloydstellar_add_update_check(${target})
        target_compile_definitions(${target} PUBLIC
            SYD_SINGLE=${ARG_SINGLE}
            JUCE_WEB_BROWSER=0
            JUCE_VST3_CAN_REPLACE_VST2=0
            JUCE_VST3_EMULATE_MIDI_CC_WITH_PARAMETERS=0  # exactly 215 (Single 37) host parameters, no MIDI CC stand-ins (decision 17)
            JUCE_DISPLAY_SPLASH_SCREEN=0)
        target_link_libraries(${target}
            PRIVATE
                syd_core
                syd_preset_data
                syd_ui_data
                juce::juce_audio_utils
            PUBLIC
                juce::juce_recommended_config_flags
                juce::juce_recommended_lto_flags
                juce::juce_recommended_warning_flags)

        # headless screenshot of the editor and a processor self test
        if(ARG_SINGLE)
            set(toolName syd-ui-snapshot-single)
        else()
            set(toolName syd-ui-snapshot)
        endif()
        juce_add_console_app(${toolName} PRODUCT_NAME "${toolName}")
        target_sources(${toolName} PRIVATE src/tools/syd-ui-snapshot/main.cpp src/tools/common/Platform.cpp ${SYD_PLUGIN_SOURCES})
        target_include_directories(${toolName} PRIVATE src/plugin src/tools)
        lloydstellar_add_update_check(${toolName})
        target_compile_definitions(${toolName} PRIVATE
            SYD_SINGLE=${ARG_SINGLE}
            JucePlugin_Name="${ARG_PRODUCT_NAME}"
            JucePlugin_VersionString="${PROJECT_VERSION}"
            JUCE_WEB_BROWSER=0
            JUCE_USE_CURL=0)
        target_link_libraries(${toolName} PRIVATE
            syd_core syd_preset_data syd_ui_data juce::juce_audio_utils juce::juce_gui_extra juce::juce_recommended_config_flags)
        if(SYD_BUILD_TESTS)
            add_test(NAME ${toolName} COMMAND ${toolName} --selftest)
            set_tests_properties(${toolName} PROPERTIES ENVIRONMENT "LLOYDSTELLAR_NO_UPDATE_CHECK=1")
        endif()

        # offline host test: plugin output against the engine, features, state, real-time safety,
        # and the CPU measurements (--cpu, --ui-cpu)
        if(SYD_BUILD_TESTS)
            if(ARG_SINGLE)
                set(checkName syd-plugin-check-single)
            else()
                set(checkName syd-plugin-check)
            endif()
            juce_add_console_app(${checkName} PRODUCT_NAME "${checkName}")
            target_sources(${checkName} PRIVATE src/tools/syd-plugin-check/main.cpp src/tools/common/Platform.cpp ${SYD_PLUGIN_SOURCES})
            target_include_directories(${checkName} PRIVATE src/plugin src/tools)
            lloydstellar_add_update_check(${checkName})
            target_compile_definitions(${checkName} PRIVATE
                SYD_SINGLE=${ARG_SINGLE}
                JucePlugin_Name="${ARG_PRODUCT_NAME}"
                JucePlugin_VersionString="${PROJECT_VERSION}"
                JUCE_WEB_BROWSER=0
                JUCE_USE_CURL=0
                JUCE_MODAL_LOOPS_PERMITTED=1)
            target_link_libraries(${checkName} PRIVATE
                syd_core syd_preset_data syd_ui_data juce::juce_audio_utils juce::juce_gui_extra juce::juce_recommended_config_flags)
            add_test(NAME ${checkName} COMMAND ${checkName})
            set_tests_properties(${checkName} PROPERTIES ENVIRONMENT "LLOYDSTELLAR_NO_UPDATE_CHECK=1")
        endif()
    endfunction()

    syd_add_plugin(SydDrums
        PRODUCT_NAME "Syd Drums"
        PLUGIN_CODE Sdrm
        BUNDLE_ID com.lloydstellar.syddrums
        LV2URI "https://github.com/lloydstellar/syd-drums"
        SINGLE 0)

    option(SYD_BUILD_SINGLE "Also build Syd Drums Single" ON)
    if(SYD_BUILD_SINGLE)
        syd_add_plugin(SydDrumsSingle
            PRODUCT_NAME "Syd Drums Single"
            PLUGIN_CODE Sdrs
            BUNDLE_ID com.lloydstellar.syddrumssingle
            LV2URI "https://github.com/lloydstellar/syd-drums/single"
            SINGLE 1)
    endif()
endif()

# Windows: the C++ runtime inside the plug-ins, so users need no Visual C++ redistributable.
# Set on every target of this file, the core included, so they all link the same runtime.
if(MSVC)
    get_property(syd_targets DIRECTORY PROPERTY BUILDSYSTEM_TARGETS)
    foreach(t IN LISTS syd_targets)
        get_target_property(type ${t} TYPE)
        if(NOT type STREQUAL "INTERFACE_LIBRARY" AND NOT type STREQUAL "UTILITY")
            set_property(TARGET ${t} PROPERTY MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
        endif()
    endforeach()
endif()
