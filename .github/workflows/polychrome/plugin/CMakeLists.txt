cmake_minimum_required(VERSION 3.25)

project(Italosynth VERSION 0.1.0 LANGUAGES CXX)

# Path to the Steinberg VST3 SDK. Pass it with -DSMTG_SDK_PATH=/path/to/vst3sdk
# or set the environment variable VST3_SDK_PATH.
if(NOT SMTG_SDK_PATH)
    if(DEFINED ENV{VST3_SDK_PATH})
        set(SMTG_SDK_PATH "$ENV{VST3_SDK_PATH}")
    else()
        message(FATAL_ERROR "Set SMTG_SDK_PATH to the VST3 SDK folder.")
    endif()
endif()

if(NOT EXISTS "${SMTG_SDK_PATH}/public.sdk")
    message(FATAL_ERROR "No public.sdk in ${SMTG_SDK_PATH}")
endif()

set(SMTG_ENABLE_VST3_PLUGIN_EXAMPLES OFF CACHE BOOL "" FORCE)
set(SMTG_ENABLE_VST3_HOSTING_EXAMPLES OFF CACHE BOOL "" FORCE)
set(SMTG_ENABLE_WAYLAND_SUPPORT OFF CACHE BOOL "" FORCE)
set(SMTG_ENABLE_PLUGIN_HOST OFF CACHE BOOL "" FORCE)
set(SMTG_ENABLE_AUDIOTEST OFF CACHE BOOL "" FORCE)
option(POLY_BUILD_GUI "Build the VSTGUI editor (needs a desktop SDK)" OFF)
if(POLY_BUILD_GUI)
    set(SMTG_ENABLE_VSTGUI_SUPPORT ON CACHE BOOL "" FORCE)
else()
    set(SMTG_ENABLE_VSTGUI_SUPPORT OFF CACHE BOOL "" FORCE)
endif()
set(SMTG_ENABLE_ARA_SUPPORT OFF CACHE BOOL "" FORCE)
set(SMTG_RUN_VST_VALIDATOR OFF CACHE BOOL "" FORCE)
set(SMTG_CREATE_PLUGIN_LINK OFF CACHE BOOL "" FORCE)

add_subdirectory("${SMTG_SDK_PATH}" "${CMAKE_BINARY_DIR}/vst3sdk")

set(plugin_sources
    ${SMTG_SDK_PATH}/public.sdk/source/vst/vstsinglecomponenteffect.cpp
    Source/Entry.cpp
    Source/Processor.cpp
    Source/Processor.h
    Source/ParamIds.h
    Source/GuiControls.h
    Source/dsp/Math.h
    Source/dsp/MasterOscillator.h
    Source/dsp/DividerChain.h
    Source/dsp/Mixer.h
    Source/dsp/KeyGate.h
    Source/dsp/Filters.h
    Source/dsp/PercussiveSection.h
    Source/dsp/Envelope.h
    Source/dsp/SectionUnit.h
    Source/dsp/ChorusBbd.h
    Source/dsp/Phaser.h
    Source/dsp/Animator.h
    Source/dsp/Equalizer5.h
    Source/Presets.h
)

# Platform module entry (ModuleEntry / InitDll / bundle entry).
if(SMTG_WIN)
    list(APPEND plugin_sources ${SMTG_SDK_PATH}/public.sdk/source/main/dllmain.cpp)
elseif(SMTG_MAC)
    list(APPEND plugin_sources ${SMTG_SDK_PATH}/public.sdk/source/main/macmain.cpp)
else()
    list(APPEND plugin_sources ${SMTG_SDK_PATH}/public.sdk/source/main/linuxmain.cpp)
endif()

smtg_add_vst3plugin(Italosynth ${plugin_sources})

target_compile_features(Italosynth PUBLIC cxx_std_17)
target_include_directories(Italosynth PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/Source)

target_link_libraries(Italosynth PRIVATE sdk)

if(SMTG_MAC)
    smtg_target_set_bundle(Italosynth
        BUNDLE_IDENTIFIER "com.freebuffaudio.italosynth"
        COMPANY_NAME "Freebuff Audio")
endif()

if(SMTG_LINUX)
    target_link_libraries(Italosynth PRIVATE pthread)
endif()

if(POLY_BUILD_GUI)
    target_sources(Italosynth PRIVATE Source/Editor.cpp Source/Editor.h)
    target_compile_definitions(Italosynth PRIVATE POLY_HAS_GUI=1)
    target_link_libraries(Italosynth PRIVATE vstgui_support)
endif()

# Offline smoke test: loads the plugin class, sends notes, writes a WAV.
option(POLY_BUILD_SMOKE_TEST "Build the offline smoke test" ON)

if(POLY_BUILD_SMOKE_TEST)
    add_executable(poly_smoke
        tests/smoke_host.cpp
        Source/GuiControls.h
        Source/Processor.cpp
        ${SMTG_SDK_PATH}/public.sdk/source/vst/vstsinglecomponenteffect.cpp
        ${SMTG_SDK_PATH}/public.sdk/source/vst/hosting/eventlist.cpp
    )
    target_compile_features(poly_smoke PRIVATE cxx_std_17)
    target_include_directories(poly_smoke PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/Source)
    target_link_libraries(poly_smoke PRIVATE sdk base pluginterfaces)

    # Build the test with AddressSanitizer to find memory errors:
    #   cmake -S . -B build -DPOLY_ASAN=ON ...
    option(POLY_ASAN "Build the smoke test with AddressSanitizer" OFF)
    if(POLY_ASAN)
        target_compile_options(poly_smoke PRIVATE -fsanitize=address -fno-omit-frame-pointer -g)
        target_link_options(poly_smoke PRIVATE -fsanitize=address)
    endif()
endif()
