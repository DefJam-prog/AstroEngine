add_executable(astro_linux_graphics_smoke
    "${PROJECT_SOURCE_DIR}/tests/platform/sdl_bgfx_window/main.cpp"
    "${PROJECT_SOURCE_DIR}/editor/SdlBgfxWindowContext.cpp"
    "${PROJECT_SOURCE_DIR}/editor/VulkanSurfaceFormatProbe.cpp")
target_include_directories(astro_linux_graphics_smoke PRIVATE
    "${PROJECT_SOURCE_DIR}/editor"
    "${PROJECT_SOURCE_DIR}/engine/core/include"
    "${ASTRO_SPIKE_DEPS}/bgfx/include"
    "${ASTRO_SPIKE_DEPS}/bgfx/3rdparty/khronos/vulkan-local"
    "${ASTRO_SPIKE_DEPS}/bx/include")
target_compile_features(astro_linux_graphics_smoke PRIVATE cxx_std_20)
target_compile_options(astro_linux_graphics_smoke PRIVATE -Wall -Wextra -Wpedantic)
target_link_libraries(astro_linux_graphics_smoke PRIVATE SDL3::SDL3-static
    spike_bgfx spike_bx spike_bimg Vulkan::Vulkan X11::X11 dl rt pthread)

if(BUILD_TESTING)
    add_test(NAME editor.sdl_bgfx_window.x11_vulkan.integration COMMAND astro_linux_graphics_smoke)
    set_tests_properties(editor.sdl_bgfx_window.x11_vulkan.integration PROPERTIES
        LABELS "integration;editor;platform;graphics;vulkan" TIMEOUT 30 RUN_SERIAL TRUE)
endif()
