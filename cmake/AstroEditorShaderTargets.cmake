include_guard(GLOBAL)

function(_astro_add_editor_spirv_shader output_path shaderc bgfx_root source_path shader_type varying_path)
    set(include_arguments)
    foreach(include_path IN LISTS ARGN)
        list(APPEND include_arguments -i "${include_path}")
    endforeach()

    add_custom_command(OUTPUT "${output_path}"
        COMMAND "${CMAKE_COMMAND}" -E make_directory "${ASTRO_EDITOR_VULKAN_SHADER_OUTPUT_DIR}"
        COMMAND "${shaderc}" -f "${source_path}" -o "${output_path}"
            --type "${shader_type}" --platform linux -p spirv
            --varyingdef "${varying_path}" ${include_arguments}
        DEPENDS "${source_path}" "${varying_path}"
            "${bgfx_root}/src/bgfx_shader.sh"
            "${bgfx_root}/examples/common/shaderlib.sh"
            "${shaderc}"
        VERBATIM)
endfunction()

function(astro_add_editor_vulkan_shaders target_name shaderc editor_shader_root bgfx_root output_directory)
    foreach(required IN ITEMS "${shaderc}"
            "${bgfx_root}/src/bgfx_shader.sh"
            "${bgfx_root}/examples/common/shaderlib.sh")
        if(NOT EXISTS "${required}")
            message(FATAL_ERROR "Linux Editor shader input/tool is missing: ${required}")
        endif()
    endforeach()

    set(ASTRO_EDITOR_VULKAN_SHADER_OUTPUT_DIR "${output_directory}/vulkan")
    set(_scene_include "${bgfx_root}/src")
    set(_common_include "${bgfx_root}/examples/common")
    set(_imgui_source "${bgfx_root}/examples/common/imgui")
    set(_cubes_source "${bgfx_root}/examples/01-cubes")
    set(_stencil_source "${bgfx_root}/examples/13-stencil")
    set(_shader_outputs)

    _astro_add_editor_spirv_shader("${ASTRO_EDITOR_VULKAN_SHADER_OUTPUT_DIR}/fs_scene_color.bin"
        "${shaderc}" "${bgfx_root}" "${editor_shader_root}/scene_color.sc" fragment
        "${editor_shader_root}/scene_color.varying.def.sc" "${_scene_include}" "${_common_include}")
    _astro_add_editor_spirv_shader("${ASTRO_EDITOR_VULKAN_SHADER_OUTPUT_DIR}/fs_scene_textured.bin"
        "${shaderc}" "${bgfx_root}" "${editor_shader_root}/scene_textured.sc" fragment
        "${editor_shader_root}/scene_textured.varying.def.sc" "${_scene_include}" "${_common_include}")
    _astro_add_editor_spirv_shader("${ASTRO_EDITOR_VULKAN_SHADER_OUTPUT_DIR}/vs_scene_lit_color.bin"
        "${shaderc}" "${bgfx_root}" "${editor_shader_root}/scene_lit_color.vs.sc" vertex
        "${editor_shader_root}/scene_lit_color.varying.def.sc" "${_scene_include}")
    _astro_add_editor_spirv_shader("${ASTRO_EDITOR_VULKAN_SHADER_OUTPUT_DIR}/fs_scene_lit_color.bin"
        "${shaderc}" "${bgfx_root}" "${editor_shader_root}/scene_lit_color.fs.sc" fragment
        "${editor_shader_root}/scene_lit_color.varying.def.sc" "${_scene_include}")
    _astro_add_editor_spirv_shader("${ASTRO_EDITOR_VULKAN_SHADER_OUTPUT_DIR}/vs_scene_lit_textured.bin"
        "${shaderc}" "${bgfx_root}" "${editor_shader_root}/scene_lit_textured.vs.sc" vertex
        "${editor_shader_root}/scene_lit_textured.varying.def.sc" "${_scene_include}")
    _astro_add_editor_spirv_shader("${ASTRO_EDITOR_VULKAN_SHADER_OUTPUT_DIR}/fs_scene_lit_textured.bin"
        "${shaderc}" "${bgfx_root}" "${editor_shader_root}/scene_lit_textured.fs.sc" fragment
        "${editor_shader_root}/scene_lit_textured.varying.def.sc" "${_scene_include}")
    _astro_add_editor_spirv_shader("${ASTRO_EDITOR_VULKAN_SHADER_OUTPUT_DIR}/vs_ocornut_imgui.bin"
        "${shaderc}" "${bgfx_root}" "${_imgui_source}/vs_ocornut_imgui.sc" vertex
        "${_imgui_source}/varying.def.sc" "${_scene_include}" "${_common_include}")
    _astro_add_editor_spirv_shader("${ASTRO_EDITOR_VULKAN_SHADER_OUTPUT_DIR}/fs_ocornut_imgui.bin"
        "${shaderc}" "${bgfx_root}" "${_imgui_source}/fs_ocornut_imgui.sc" fragment
        "${_imgui_source}/varying.def.sc" "${_scene_include}" "${_common_include}")
    _astro_add_editor_spirv_shader("${ASTRO_EDITOR_VULKAN_SHADER_OUTPUT_DIR}/vs_cubes.bin"
        "${shaderc}" "${bgfx_root}" "${_cubes_source}/vs_cubes.sc" vertex
        "${_cubes_source}/varying.def.sc" "${_scene_include}" "${_common_include}")
    _astro_add_editor_spirv_shader("${ASTRO_EDITOR_VULKAN_SHADER_OUTPUT_DIR}/vs_stencil_texture.bin"
        "${shaderc}" "${bgfx_root}" "${_stencil_source}/vs_stencil_texture.sc" vertex
        "${_stencil_source}/varying.def.sc" "${_scene_include}" "${_common_include}")

    foreach(output_name IN ITEMS fs_scene_color fs_scene_textured vs_scene_lit_color fs_scene_lit_color
            vs_scene_lit_textured fs_scene_lit_textured vs_ocornut_imgui fs_ocornut_imgui vs_cubes vs_stencil_texture)
        list(APPEND _shader_outputs "${ASTRO_EDITOR_VULKAN_SHADER_OUTPUT_DIR}/${output_name}.bin")
    endforeach()
    add_custom_target(${target_name} ALL DEPENDS ${_shader_outputs})
endfunction()
