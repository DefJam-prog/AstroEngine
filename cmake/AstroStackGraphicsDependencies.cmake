include_guard(GLOBAL)

set(ASTRO_SPIKE_DEPS "${PROJECT_SOURCE_DIR}/build/spike-deps" CACHE PATH "Local experiment dependency cache")
if(WIN32 AND MSVC AND CMAKE_SIZEOF_VOID_P EQUAL 8)
    set(ASTRO_GRAPHICS_DEPENDENCY_PROFILE "win64_vs2022")
elseif(CMAKE_SYSTEM_NAME STREQUAL "Linux" AND ASTRO_BUILD_LINUX_GRAPHICS_SMOKE
        AND NOT ASTRO_BUILD_EDITOR AND NOT ASTRO_BUILD_STACK_SPIKE
        AND NOT ASTRO_BUILD_GAME_UI_DEMO AND NOT ASTRO_BUILD_2D_PLAYGROUND)
    if(NOT CMAKE_SIZEOF_VOID_P EQUAL 8 OR NOT CMAKE_CXX_COMPILER_ID STREQUAL "GNU")
        message(FATAL_ERROR "The cached Linux64 BGFX graphics smoke profile requires x64 GCC")
    endif()
    if(NOT CMAKE_BUILD_TYPE STREQUAL "Release")
        message(FATAL_ERROR "The cached Linux64 BGFX graphics smoke profile currently requires CMAKE_BUILD_TYPE=Release")
    endif()
    set(ASTRO_GRAPHICS_DEPENDENCY_PROFILE "linux64_gcc")
else()
    message(FATAL_ERROR
        "Graphics dependencies support Windows x64 MSVC; Linux x64 GCC Release is available only for ASTRO_BUILD_LINUX_GRAPHICS_SMOKE without Editor/runtime demos")
endif()

if(ASTRO_BUILD_LINUX_GRAPHICS_SMOKE AND NOT CMAKE_SYSTEM_NAME STREQUAL "Linux")
    message(FATAL_ERROR "ASTRO_BUILD_LINUX_GRAPHICS_SMOKE is available only when configuring for Linux")
endif()

if(ASTRO_GRAPHICS_DEPENDENCY_PROFILE STREQUAL "win64_vs2022")
    set(_astro_graphics_required SDL/CMakeLists.txt imgui/imgui.cpp bgfx/include/bgfx/bgfx.h bx/include/bx/math.h)
else()
    set(_astro_graphics_required SDL/CMakeLists.txt bgfx/include/bgfx/bgfx.h bx/include/bx/math.h
        bgfx/.build/linux64_gcc/bin/libbgfxRelease.a bgfx/.build/linux64_gcc/bin/libbimgRelease.a
        bgfx/.build/linux64_gcc/bin/libbxRelease.a)
endif()
foreach(required IN LISTS _astro_graphics_required)
    if(NOT EXISTS "${ASTRO_SPIKE_DEPS}/${required}")
        message(FATAL_ERROR "Missing ${required}; prepare dependencies explicitly; configuration never downloads them")
    endif()
endforeach()

if(ASTRO_GRAPHICS_DEPENDENCY_PROFILE STREQUAL "linux64_gcc")
    set(SDL_SHARED OFF CACHE BOOL "" FORCE)
    set(SDL_STATIC ON CACHE BOOL "" FORCE)
    set(SDL_TEST_LIBRARY OFF CACHE BOOL "" FORCE)
    set(SDL_TESTS OFF CACHE BOOL "" FORCE)
    set(SDL_EXAMPLES OFF CACHE BOOL "" FORCE)
    add_subdirectory("${ASTRO_SPIKE_DEPS}/SDL" "${CMAKE_CURRENT_BINARY_DIR}/SDL" EXCLUDE_FROM_ALL)
    find_package(Vulkan REQUIRED)
    find_package(X11 REQUIRED)

    set(_astro_linux_bgfx_lib_dir "${ASTRO_SPIKE_DEPS}/bgfx/.build/linux64_gcc/bin")
    foreach(lib IN ITEMS bgfx bimg bx)
        add_library(spike_${lib} STATIC IMPORTED GLOBAL)
        set_target_properties(spike_${lib} PROPERTIES
            IMPORTED_CONFIGURATIONS RELEASE
            IMPORTED_LOCATION_RELEASE "${_astro_linux_bgfx_lib_dir}/lib${lib}Release.a")
    endforeach()
    return()
endif()

set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
set(SDL_SHARED OFF CACHE BOOL "" FORCE)
set(SDL_STATIC ON CACHE BOOL "" FORCE)
set(SDL_TEST_LIBRARY OFF CACHE BOOL "" FORCE)
set(SDL_TESTS OFF CACHE BOOL "" FORCE)
add_subdirectory("${ASTRO_SPIKE_DEPS}/SDL" "${CMAKE_CURRENT_BINARY_DIR}/SDL" EXCLUDE_FROM_ALL)

foreach(lib IN ITEMS bgfx bimg bx)
    add_library(spike_${lib} STATIC IMPORTED GLOBAL)
    set_target_properties(spike_${lib} PROPERTIES
        IMPORTED_CONFIGURATIONS "DEBUG;RELEASE"
        IMPORTED_LOCATION_DEBUG "${ASTRO_SPIKE_DEPS}/bgfx/.build/win64_vs2022/bin/${lib}Debug.lib"
        IMPORTED_LOCATION_RELEASE "${ASTRO_SPIKE_DEPS}/bgfx/.build/win64_vs2022/bin/${lib}Release.lib")
endforeach()

set(imgui "${ASTRO_SPIKE_DEPS}/imgui")
add_library(spike_imgui STATIC
    "${imgui}/imgui.cpp" "${imgui}/imgui_draw.cpp"
    "${imgui}/imgui_tables.cpp" "${imgui}/imgui_widgets.cpp"
    "${imgui}/backends/imgui_impl_sdl3.cpp")
target_include_directories(spike_imgui PUBLIC "${imgui}" "${imgui}/backends")
target_link_libraries(spike_imgui PUBLIC SDL3::SDL3-static)
