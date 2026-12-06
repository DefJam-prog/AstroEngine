set(expected
    fs_scene_color.bin
    fs_scene_textured.bin
    vs_scene_lit_color.bin
    fs_scene_lit_color.bin
    vs_scene_lit_textured.bin
    fs_scene_lit_textured.bin
    vs_ocornut_imgui.bin
    fs_ocornut_imgui.bin
    vs_cubes.bin
    vs_stencil_texture.bin)

foreach(name IN LISTS expected)
    set(path "${SHADER_DIR}/${name}")
    if(NOT EXISTS "${path}")
        message(FATAL_ERROR "Expected Linux Vulkan shader output is missing: ${path}")
    endif()
    file(SIZE "${path}" size)
    if(size LESS 1)
        message(FATAL_ERROR "Linux Vulkan shader output is empty: ${path}")
    endif()
endforeach()
