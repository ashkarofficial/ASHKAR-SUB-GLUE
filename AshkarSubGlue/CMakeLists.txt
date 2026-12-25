cmake_minimum_required(VERSION 3.22)

if(MSVC)
    cmake_policy(SET CMP0091 NEW)
    set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
endif()

if(APPLE)
    set(CMAKE_OSX_DEPLOYMENT_TARGET "11.0" CACHE STRING "Minimum macOS version (Big Sur 11.0 for Universal 2 ARM64+x86_64)")
    set(CMAKE_OSX_ARCHITECTURES "arm64;x86_64" CACHE STRING "macOS Universal 2 Architectures")
endif()

project(AshkarSubGlue VERSION 1.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

set(ASHKAR_LICENSE_API_URL "https://ashkar-license-center.YOUR_SUBDOMAIN.workers.dev" CACHE STRING "Cloudflare Worker Licensing API URL")
set(ASHKAR_ED25519_PUBKEY_HEX "0000000000000000000000000000000000000000000000000000000000000000" CACHE STRING "Ed25519 32-byte Public Key Hex")
set(ASHKAR_PURCHASE_URL "https://ashkaraudio.com/products/ashkar-sub-glue" CACHE STRING "Purchase URL")
set(ASHKAR_SUPPORT_URL "https://ashkaraudio.com/support" CACHE STRING "Support URL")

option(ASHKAR_ENABLE_AAX "Enable AAX Native target (requires official Avid AAX SDK & PACE signing for Pro Tools retail)" OFF)
set(ASHKAR_AAX_SDK_PATH "" CACHE PATH "Path to official Avid AAX SDK root")
option(ASHKAR_COPY_PLUGIN_AFTER_BUILD "Copy built plugin to local system plugin folder after build" OFF)

if(APPLE)
    set(ASHKAR_PLUGIN_FORMATS VST3 AU Standalone)
else()
    set(ASHKAR_PLUGIN_FORMATS VST3 Standalone)
endif()

include(FetchContent)
FetchContent_Declare(
    JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG 8.0.15
)
FetchContent_MakeAvailable(JUCE)

if(ASHKAR_ENABLE_AAX)
    if(EXISTS "${ASHKAR_AAX_SDK_PATH}")
        juce_set_aax_sdk_path("${ASHKAR_AAX_SDK_PATH}")
        list(APPEND ASHKAR_PLUGIN_FORMATS AAX)
        message(STATUS "ASHKAR SUB-GLUE: AAX Native enabled via SDK at ${ASHKAR_AAX_SDK_PATH}")
    else()
        message(FATAL_ERROR "ASHKAR_ENABLE_AAX=ON requires a valid official Avid AAX SDK at ASHKAR_AAX_SDK_PATH.")
    endif()
endif()

juce_add_plugin(AshkarSubGlue
    COMPANY_NAME "ASHKAR"
    COMPANY_WEBSITE "https://ashkaraudio.com"
    COMPANY_EMAIL "support@ashkaraudio.com"
    BUNDLE_ID "com.ashkaraudio.subglue"
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS TRUE
    COPY_PLUGIN_AFTER_BUILD ${ASHKAR_COPY_PLUGIN_AFTER_BUILD}
    PLUGIN_MANUFACTURER_CODE Ashk
    PLUGIN_CODE Asg3
    AU_MAIN_TYPE kAudioUnitType_Effect
    AU_SANDBOX_SAFE TRUE
    VST3_CATEGORIES "Fx|Dynamics"
    AAX_CATEGORY AAX_ePlugInCategory_Dynamics
    FORMATS ${ASHKAR_PLUGIN_FORMATS}
    PRODUCT_NAME "ASHKAR SUB-GLUE"
)

target_sources(AshkarSubGlue
    PRIVATE
        Source/PluginProcessor.cpp
        Source/PluginProcessor.h
        Source/PluginEditor.cpp
        Source/PluginEditor.h
        Source/DSP/FastBiquad.h
        Source/DSP/KickDetector.h
        Source/DSP/SidechainDucker.h
        Source/DSP/DynamicFrequencyDucker.h
        Source/DSP/PhaseAligner.h
        Source/DSP/BassEnhancer.h
        Source/DSP/SignalAnalyzer.h
        Source/Presets/PresetManager.h
        Source/License/LicenseConfig.h
        Source/License/Ed25519Verify.h
        Source/License/HardwareId.h
        Source/License/LicenseStorage.h
        Source/License/LicenseClient.h
        Source/License/LicenseManager.h
        Source/UI/AshkarLookAndFeel.h
        Source/UI/ActivationComponent.h
        Source/UI/LicenseStatusComponent.h
)

target_compile_definitions(AshkarSubGlue
    PUBLIC
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
        JUCE_VST3_CAN_REPLACE_VST2=0
        ASHKAR_PRODUCT_ID="ASHKAR_SUB_GLUE"
        ASHKAR_PRODUCT_NUMBER="003"
        ASHKAR_PRODUCT_VERSION="1.0.0"
        ASHKAR_LICENSE_API_URL="${ASHKAR_LICENSE_API_URL}"
        ASHKAR_ED25519_PUBKEY_HEX="${ASHKAR_ED25519_PUBKEY_HEX}"
        ASHKAR_PURCHASE_URL="${ASHKAR_PURCHASE_URL}"
        ASHKAR_SUPPORT_URL="${ASHKAR_SUPPORT_URL}"
)

target_link_libraries(AshkarSubGlue
    PRIVATE
        juce::juce_audio_utils
        juce::juce_dsp
        $<$<PLATFORM_ID:Windows>:crypt32>
        $<$<PLATFORM_ID:Windows>:winhttp>
        $<$<PLATFORM_ID:Windows>:advapi32>
        $<$<PLATFORM_ID:Darwin>:-framework CoreFoundation>
        $<$<PLATFORM_ID:Darwin>:-framework IOKit>
        $<$<PLATFORM_ID:Darwin>:-framework Security>
    PUBLIC
        juce::juce_recommended_config_flags
        $<$<NOT:$<CXX_COMPILER_ID:MSVC>>:juce::juce_recommended_lto_flags>
        juce::juce_recommended_warning_flags
)

juce_generate_juce_header(AshkarSubGlue)
