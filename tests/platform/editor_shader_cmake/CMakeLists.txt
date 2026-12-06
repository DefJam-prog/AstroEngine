cmake_minimum_required(VERSION 3.20)
project(AstroEditorShaderCMakeSmoke LANGUAGES NONE)
include(CTest)

get_filename_component(ASTRO_ROOT "${CMAKE_CURRENT_LIST_DIR}/../../.." ABSOLUTE)
set(ASTRO_BGFX_ROOT "${ASTRO_ROOT}/build/spike-deps/bgfx" CACHE PATH "Local BGFX source cache")
set(ASTRO_SHADERC "${ASTRO_BGFX_ROOT}/.build/linux64_gcc/bin/shadercRelease" CACHE FILEPATH
    "Locally built Linux BGFX shaderc executable")
set(ASTRO_EDITOR_SHADER_OUTPUT_DIR "${CMAKE_CURRENT_BINARY_DIR}/shaders")

include("${ASTRO_ROOT}/cmake/AstroEditorShaderTargets.cmake")
astro_add_editor_vulkan_shaders(astro_editor_vulkan_shaders "${ASTRO_SHADERC}"
    "${ASTRO_ROOT}/editor/shaders" "${ASTRO_BGFX_ROOT}" "${ASTRO_EDITOR_SHADER_OUTPUT_DIR}")

if(BUILD_TESTING)
    add_test(NAME editor.vulkan_shader_outputs.integration
        COMMAND "${CMAKE_COMMAND}"
            "-DSHADER_DIR=${ASTRO_EDITOR_SHADER_OUTPUT_DIR}/vulkan"
            -P "${CMAKE_CURRENT_LIST_DIR}/verify_shader_outputs.cmake")
    set_tests_properties(editor.vulkan_shader_outputs.integration PROPERTIES
        LABELS "integration;editor;graphics;shaders;platform" TIMEOUT 15)
endif()
