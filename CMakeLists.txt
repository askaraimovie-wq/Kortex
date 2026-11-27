cmake_minimum_required(VERSION 3.19.0)

# ==============================================================================
# KORTEX VERSION CONTROL (Change ONLY here for v1.1.0..9 -> v1.2.0)
# ==============================================================================
set(KORTEX_VERSION_MAJOR 1)
set(KORTEX_VERSION_MINOR 1)
set(KORTEX_VERSION_PATCH 0)
set(KORTEX_VERSION "${KORTEX_VERSION_MAJOR}.${KORTEX_VERSION_MINOR}.${KORTEX_VERSION_PATCH}")

project(Kortex
    VERSION ${KORTEX_VERSION}.0
    DESCRIPTION "Kortex by Noise Mu6ix Studio - Universal Low-RAM Low-CPU VST3 Sampler"
    LANGUAGES CXX C
)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

set(SMTG_ENABLE_VST3_PLUGIN_EXAMPLES OFF CACHE BOOL "" FORCE)
set(SMTG_ENABLE_VST3_HOSTING_EXAMPLES OFF CACHE BOOL "" FORCE)
set(SMTG_ADD_VST3_PLUGINS_SAMPLES OFF CACHE BOOL "" FORCE)
set(SMTG_ADD_VST3_HOSTING_SAMPLES OFF CACHE BOOL "" FORCE)
set(SMTG_ADD_VST3_UTILITIES ON CACHE BOOL "" FORCE)
set(SMTG_CREATE_PLUGIN_LINK OFF CACHE BOOL "" FORCE)
set(SMTG_RUN_VST_VALIDATOR OFF CACHE BOOL "" FORCE)
set(SMTG_ADD_VSTGUI ON CACHE BOOL "" FORCE)
set(SMTG_ENABLE_VSTGUI_SUPPORT ON CACHE BOOL "" FORCE)

set(vst3sdk_SOURCE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/vst3sdk")
if(NOT EXISTS "${vst3sdk_SOURCE_DIR}/CMakeLists.txt")
    message(FATAL_ERROR "vst3sdk not found at ${vst3sdk_SOURCE_DIR}. Run via GitHub Actions or clone steinbergmedia/vst3sdk.")
endif()

add_subdirectory(${vst3sdk_SOURCE_DIR} ${PROJECT_BINARY_DIR}/vst3sdk)

set(KORTEX_SOURCES
    SamplerEngine.h
    PluginProcessor.cpp
    PluginEditor.cpp
    ${vst3sdk_SOURCE_DIR}/public.sdk/source/vst/vstsinglecomponenteffect.cpp
)

if(WIN32)
    list(APPEND KORTEX_SOURCES
        ${vst3sdk_SOURCE_DIR}/public.sdk/source/main/dllmain.cpp
    )
endif()

smtg_add_vst3plugin(Kortex ${KORTEX_SOURCES})

target_compile_definitions(Kortex PRIVATE
    KORTEX_VERSION_STR="${KORTEX_VERSION}"
)

target_include_directories(Kortex PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${vst3sdk_SOURCE_DIR}
    ${vst3sdk_SOURCE_DIR}/vstgui4
)

target_link_libraries(Kortex PRIVATE
    sdk
    vstgui_support
)

if(MSVC)
    target_compile_definitions(Kortex PRIVATE
        NOMINMAX
        _CRT_SECURE_NO_WARNINGS
    )
    target_compile_options(Kortex PRIVATE
        /O2
        /fp:fast
        /EHsc
        /utf-8
    )
endif()
