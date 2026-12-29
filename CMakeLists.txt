cmake_minimum_required(VERSION 3.22)
cmake_policy(SET CMP0091 NEW)

if(APPLE)
    if(NOT DEFINED CMAKE_OSX_DEPLOYMENT_TARGET)
        set(CMAKE_OSX_DEPLOYMENT_TARGET "10.15" CACHE STRING "Minimum macOS deployment version")
    endif()
    option(ALCHEMY_MACOS_UNIVERSAL "Build macOS Universal Binary (arm64 + x86_64)" OFF)
    if(ALCHEMY_MACOS_UNIVERSAL AND NOT CMAKE_OSX_ARCHITECTURES)
        set(CMAKE_OSX_ARCHITECTURES "arm64;x86_64" CACHE STRING "macOS architectures" FORCE)
    endif()
endif()

project(PrateekVocalAlchemy VERSION 1.5.0 LANGUAGES C CXX)

if(MSVC)
    set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
endif()

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Detect a local JUCE installation first, otherwise fetch JUCE 8.0.4 via FetchContent
find_package(JUCE CONFIG QUIET)

if(NOT JUCE_FOUND)
    set(_local_juce_candidates
        "${CMAKE_CURRENT_SOURCE_DIR}/JUCE"
        "${CMAKE_CURRENT_SOURCE_DIR}/../JUCE"
        "$ENV{HOME}/JUCE"
        "$ENV{USERPROFILE}/JUCE"
        "/Applications/JUCE"
        "/opt/JUCE"
        "C:/JUCE"
    )

    set(_found_local_juce "")
    foreach(_candidate IN LISTS _local_juce_candidates)
        if(EXISTS "${_candidate}/CMakeLists.txt")
            set(_found_local_juce "${_candidate}")
            break()
        endif()
    endforeach()

    if(_found_local_juce)
        message(STATUS "Using local JUCE at: ${_found_local_juce}")
        add_subdirectory("${_found_local_juce}" "${CMAKE_BINARY_DIR}/JUCE" EXCLUDE_FROM_ALL)
    else()
        include(FetchContent)
        message(STATUS "Fetching JUCE 8.0.4 via FetchContent...")
        FetchContent_Declare(
            JUCE
            GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
            GIT_TAG 8.0.4
            GIT_SHALLOW TRUE
        )
        FetchContent_MakeAvailable(JUCE)
    endif()
endif()

if(APPLE)
    set(ALCHEMY_PLUGIN_FORMATS VST3 AU Standalone)
else()
    set(ALCHEMY_PLUGIN_FORMATS VST3 Standalone)
endif()

option(ALCHEMY_COPY_PLUGIN_AFTER_BUILD "Copy built plug-ins to system/user plug-in folder after build" OFF)
option(ALCHEMY_BUILD_TESTS "Build automated DSP & preset verification test suite" ON)

juce_add_plugin(PrateekVocalAlchemy
    PRODUCT_NAME "Prateek oneclick VOCALDNA"
    COMPANY_NAME "Prateek Audio"
    BUNDLE_ID "com.prateekaudio.prateekoneclickvocaldna"
    PLUGIN_MANUFACTURER_CODE Prtk
    PLUGIN_CODE Vdna
    FORMATS ${ALCHEMY_PLUGIN_FORMATS}
    COPY_PLUGIN_AFTER_BUILD ${ALCHEMY_COPY_PLUGIN_AFTER_BUILD}
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS TRUE
    VST3_CATEGORIES "Fx" "Pitch Shift" "Dynamics" "Spatial" "EQ"
    AU_MAIN_TYPE kAudioUnitType_Effect
)

juce_generate_juce_header(PrateekVocalAlchemy)

target_include_directories(PrateekVocalAlchemy
    PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/Source"
)

target_sources(PrateekVocalAlchemy
    PRIVATE
        Source/PluginProcessor.h
        Source/PluginProcessor.cpp
        Source/PluginEditor.h
        Source/PluginEditor.cpp
        Source/PresetManager.h
        Source/PresetManager.cpp
        Source/DSP/VocalDSPCommon.h
        Source/DSP/FoundationAndPitch.h
        Source/DSP/VocalDynamicsAndTone.h
        Source/DSP/DoublerAndAdlibFX.h
        Source/DSP/SpaceAndLimiter.h
        Source/UI/AlchemyLookAndFeel.h
)

target_compile_definitions(PrateekVocalAlchemy
    PUBLIC
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
        JUCE_VST3_CAN_REPLACE_VST2=0
        JUCE_DISPLAY_SPLASH_SCREEN=0
        $<$<BOOL:${WIN32}>:NOMINMAX>
        $<$<BOOL:${WIN32}>:_USE_MATH_DEFINES>
)

target_compile_options(PrateekVocalAlchemy
    PRIVATE
        $<$<CXX_COMPILER_ID:MSVC>:/utf-8 /bigobj /O2>
        $<$<OR:$<CXX_COMPILER_ID:GNU>,$<CXX_COMPILER_ID:Clang>>:-O3 -fno-math-errno>
)

target_link_libraries(PrateekVocalAlchemy
    PRIVATE
        juce::juce_audio_utils
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags
)

if(ALCHEMY_BUILD_TESTS)
    add_executable(PrateekVocalAlchemyTests
        Tests/VocalAlchemyTests.cpp
        Source/PluginProcessor.cpp
        Source/PluginEditor.cpp
        Source/PresetManager.cpp
    )
    target_include_directories(PrateekVocalAlchemyTests
        PRIVATE
            "${CMAKE_CURRENT_SOURCE_DIR}/Source"
            "${CMAKE_BINARY_DIR}/PrateekVocalAlchemy_artefacts/JuceLibraryCode"
    )
    target_compile_definitions(PrateekVocalAlchemyTests
        PRIVATE
            JUCE_WEB_BROWSER=0
            JUCE_USE_CURL=0
            JUCE_DISPLAY_SPLASH_SCREEN=0
            JUCE_STANDALONE_APPLICATION=0
            JucePlugin_Name="Prateek oneclick VOCALDNA"
            JucePlugin_Manufacturer="Prateek Audio"
            JucePlugin_IsSynth=0
            JucePlugin_WantsMidiInput=0
            JucePlugin_ProducesMidiOutput=0
            JucePlugin_IsMidiEffect=0
            JucePlugin_EditorRequiresKeyboardFocus=1
            $<$<BOOL:${WIN32}>:NOMINMAX>
            $<$<BOOL:${WIN32}>:_USE_MATH_DEFINES>
    )
    target_compile_options(PrateekVocalAlchemyTests
        PRIVATE
            $<$<OR:$<CXX_COMPILER_ID:GNU>,$<CXX_COMPILER_ID:Clang>>:-O3 -fno-math-errno>
    )
    target_link_libraries(PrateekVocalAlchemyTests
        PRIVATE
            juce::juce_audio_processors
            juce::juce_audio_utils
            juce::juce_dsp
            juce::juce_recommended_config_flags
    )
    add_dependencies(PrateekVocalAlchemyTests PrateekVocalAlchemy)
endif()
