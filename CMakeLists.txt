cmake_minimum_required(VERSION 3.22)

project(FluxRack VERSION 2.2.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

if (MSVC)
    set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
endif()

if (APPLE)
    set(CMAKE_OSX_DEPLOYMENT_TARGET "11.0" CACHE STRING "Minimum macOS deployment version")
    if (NOT CMAKE_OSX_ARCHITECTURES)
        set(CMAKE_OSX_ARCHITECTURES "arm64" CACHE STRING "macOS architectures (arm64 for Apple Silicon M-series, or arm64;x86_64 for Universal)")
    endif()
endif()

include(FetchContent)
if (POLICY CMP0169)
    cmake_policy(SET CMP0169 OLD)
endif()

# --- 1. JUCE 8.0.15 ---
if (EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/third_party/JUCE/CMakeLists.txt")
    add_subdirectory("${CMAKE_CURRENT_SOURCE_DIR}/third_party/JUCE")
else()
    FetchContent_Declare(
        JUCE
        GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
        GIT_TAG        8.0.15
        GIT_SHALLOW    TRUE
    )
    FetchContent_MakeAvailable(JUCE)
endif()

# --- 2. NeuralAmpModelerCore (MIT License) + Eigen 3.4.0 (Header-Only) ---
if (EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/third_party/NeuralAmpModelerCore/NAM/dsp.h")
    set(NAM_CORE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/third_party/NeuralAmpModelerCore")
else()
    FetchContent_Declare(
        NeuralAmpModelerCore
        GIT_REPOSITORY https://github.com/sdatkinson/NeuralAmpModelerCore.git
        GIT_TAG        98e6836298529c130241c3a54fc990a2c841f3ec
        GIT_SUBMODULES ""
    )
    FetchContent_Populate(NeuralAmpModelerCore)
    set(NAM_CORE_DIR "${neuralampmodelercore_SOURCE_DIR}")
endif()

if (EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/third_party/eigen/Eigen/Dense")
    set(EIGEN_DIR "${CMAKE_CURRENT_SOURCE_DIR}/third_party/eigen")
else()
    FetchContent_Declare(
        Eigen3Headers
        GIT_REPOSITORY https://gitlab.com/libeigen/eigen.git
        GIT_TAG        3.4.0
        GIT_SHALLOW    TRUE
    )
    FetchContent_Populate(Eigen3Headers)
    set(EIGEN_DIR "${eigen3headers_SOURCE_DIR}")
endif()

file(GLOB NAM_CORE_SOURCES
    "${NAM_CORE_DIR}/NAM/*.cpp"
    "${NAM_CORE_DIR}/NAM/*/*.cpp"
    "${NAM_CORE_DIR}/NAM/*/*/*.cpp"
)

# OBJECT library guarantees MSVC & Apple Clang linkers NEVER strip NAM's static architecture registrars (WaveNet, A2, LSTM, ConvNet, Linear)!
add_library(NeuralAmpModelerCoreLib OBJECT ${NAM_CORE_SOURCES})
target_compile_features(NeuralAmpModelerCoreLib PUBLIC cxx_std_20)
target_include_directories(NeuralAmpModelerCoreLib
    SYSTEM PUBLIC
        "${NAM_CORE_DIR}"
        "${NAM_CORE_DIR}/Dependencies/nlohmann"
        "${EIGEN_DIR}"
)
target_compile_definitions(NeuralAmpModelerCoreLib
    PUBLIC
        NAM_SAMPLE_FLOAT
        NAM_ENABLE_A2_FAST
        FLUXRACK_HAS_NAM=1
)
if (MSVC)
    target_compile_definitions(NeuralAmpModelerCoreLib PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN)
    target_compile_options(NeuralAmpModelerCoreLib PRIVATE /W0 "$<$<CONFIG:Release>:/O2>")
else()
    target_compile_options(NeuralAmpModelerCoreLib PRIVATE -w "$<$<CONFIG:Release>:-O3>")
endif()

# --- 3. FluxRack Plugin Targets ---
set(FLUXRACK_FORMATS VST3 Standalone)
if (APPLE)
    list(APPEND FLUXRACK_FORMATS AU)
endif()

juce_add_plugin(FluxRack
    COMPANY_NAME "FluxAudio"
    PLUGIN_MANUFACTURER_CODE FlxA
    PLUGIN_CODE FlxR
    FORMATS ${FLUXRACK_FORMATS}
    PRODUCT_NAME "FluxRack"
    BUNDLE_ID "com.fluxaudio.fluxrack"
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE
    VST3_CATEGORIES "Fx" "Dynamics" "Distortion" "Delay" "Reverb"
    AU_MAIN_TYPE kAudioUnitType_Effect
    VST3_AUTO_MANIFEST FALSE
)

target_sources(FluxRack
    PRIVATE
        Source/PluginProcessor.cpp
        Source/PluginProcessor.h
        Source/PluginEditor.cpp
        Source/PluginEditor.h
        Source/Parameters.h
        Source/DSP/DspUtils.h
        Source/DSP/NoiseGateModule.h
        Source/DSP/ParametricEqModule.h
        Source/DSP/FocusCompModule.h
        Source/DSP/GuitarAmpModule.h
        Source/DSP/DeEsserModule.h
        Source/DSP/TotalLevelerModule.h
        Source/DSP/EchoDelayModule.h
        Source/DSP/SpaceReverbModule.h
        Source/UI/FluxLookAndFeel.h
        Source/UI/RotaryKnob.h
        Source/UI/MeterComponents.h
        Source/UI/CompressorVisualWindow.h
        Source/UI/ModuleStages.h
        Source/UI/ModularRackChrome.h
        Source/UI/UpdateChecker.h
)

target_include_directories(FluxRack
    PRIVATE
        Source
)

target_compile_definitions(FluxRack
    PUBLIC
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
        JUCE_VST3_CAN_REPLACE_VST2=0
        DONT_SET_USING_JUCE_NAMESPACE=1
)

target_link_libraries(FluxRack
    PRIVATE
        NeuralAmpModelerCoreLib
        juce::juce_audio_utils
        juce::juce_audio_formats
        juce::juce_audio_processors
        juce::juce_dsp
        juce::juce_gui_basics
        juce::juce_gui_extra
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags
)

# --- 4. Automated Headless DSP & NAM Verification Suite ---
add_executable(FluxRackDspTests
    Tests/DspSmokeTest.cpp
    Source/Parameters.h
    Source/DSP/DspUtils.h
    Source/DSP/NoiseGateModule.h
    Source/DSP/ParametricEqModule.h
    Source/DSP/FocusCompModule.h
    Source/DSP/GuitarAmpModule.h
    Source/DSP/DeEsserModule.h
    Source/DSP/TotalLevelerModule.h
    Source/DSP/EchoDelayModule.h
    Source/DSP/SpaceReverbModule.h
    Source/UI/UpdateChecker.h
)

target_include_directories(FluxRackDspTests
    PRIVATE
        Source
)

target_compile_definitions(FluxRackDspTests
    PRIVATE
        JUCE_STANDALONE_APPLICATION=1
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
        DONT_SET_USING_JUCE_NAMESPACE=1
)

target_link_libraries(FluxRackDspTests
    PRIVATE
        NeuralAmpModelerCoreLib
        juce::juce_audio_basics
        juce::juce_audio_formats
        juce::juce_audio_processors
        juce::juce_dsp
        juce::juce_core
)
