cmake_minimum_required(VERSION 3.20)
project(AstroSdlBgfxWindowSmoke LANGUAGES CXX)
include(CTest)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

get_filename_component(ASTRO_ROOT "${CMAKE_CURRENT_LIST_DIR}/../../.." ABSOLUTE)
set(SDL3_DIR "${ASTRO_ROOT}/build/09.109-linux-sdl-probe" CACHE PATH "Cached SDL3 package")
find_package(SDL3 CONFIG REQUIRED)
find_package(Vulkan REQUIRED)
find_package(X11 REQUIRED)

set(ASTRO_BGFX_LIB_DIR "${ASTRO_ROOT}/build/spike-deps/bgfx/.build/linux64_gcc/bin" CACHE PATH
    "Prebuilt local Linux BGFX/BX/BIMG archives")
foreach(library IN ITEMS bgfx bx bimg)
    add_library(astro_${library} STATIC IMPORTED GLOBAL)
    set_target_properties(astro_${library} PROPERTIES
        IMPORTED_LOCATION "${ASTRO_BGFX_LIB_DIR}/lib${library}Release.a")
endforeach()

add_executable(astro_sdl_bgfx_window_smoke main.cpp
    "${ASTRO_ROOT}/editor/SdlBgfxWindowContext.cpp"
    "${ASTRO_ROOT}/editor/VulkanSurfaceFormatProbe.cpp")
target_include_directories(astro_sdl_bgfx_window_smoke PRIVATE
    "${ASTRO_ROOT}/editor"
    "${ASTRO_ROOT}/engine/core/include"
    "${ASTRO_ROOT}/build/spike-deps/bgfx/include"
    "${ASTRO_ROOT}/build/spike-deps/bgfx/3rdparty/khronos/vulkan-local"
    "${ASTRO_ROOT}/build/spike-deps/bx/include")
target_link_libraries(astro_sdl_bgfx_window_smoke PRIVATE SDL3::SDL3-static
    astro_bgfx astro_bx astro_bimg Vulkan::Vulkan X11::X11 dl rt pthread)

if(BUILD_TESTING)
    add_test(NAME editor.sdl_bgfx_window.x11_vulkan.integration COMMAND astro_sdl_bgfx_window_smoke)
    set_tests_properties(editor.sdl_bgfx_window.x11_vulkan.integration PROPERTIES
        LABELS "integration;editor;platform;graphics" TIMEOUT 30)
endif()
