include_guard(GLOBAL)

if(NOT WIN32 OR NOT MSVC OR NOT CMAKE_SIZEOF_VOID_P EQUAL 8)
    message(FATAL_ERROR "The local SDL/BGFX/ImGui stack currently requires Windows x64 MSVC")
endif()

set(ASTRO_SPIKE_DEPS "${PROJECT_SOURCE_DIR}/build/spike-deps" CACHE PATH "Local experiment dependency cache")
foreach(required IN ITEMS SDL/CMakeLists.txt imgui/imgui.cpp bgfx/include/bgfx/bgfx.h bx/include/bx/math.h)
    if(NOT EXISTS "${ASTRO_SPIKE_DEPS}/${required}")
        message(FATAL_ERROR "Missing ${required}; prepare dependencies explicitly; configuration never downloads them")
    endif()
endforeach()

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
