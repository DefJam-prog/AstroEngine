set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
if(WIN32)
    find_program(ASTRO_PWSH_EXECUTABLE NAMES pwsh)
    find_program(ASTRO_GIT_EXECUTABLE NAMES git)
endif()
set(ASTRO_CANDIDATE_SNAPSHOT_MANIFEST "" CACHE FILEPATH
    "Explicit native candidate snapshot manifest for post-build provenance")
set(imgui "${ASTRO_SPIKE_DEPS}/imgui")
add_executable(astro_editor main.cpp EditorExecutablePathWin32.cpp CSharpProjectBuildWin32.cpp ProjectFile.cpp ProjectPathPolicy.cpp SdlBgfxWindowContext.cpp Localization.cpp AssetBrowserModel.cpp SceneViewRenderPolicy.cpp EditorUiScalePolicy.cpp EditorWorkspaceLayoutPolicy.cpp CSharpPlayApproval.cpp CSharpCodeWorkspace.cpp CSharpCodeChangeReview.cpp CSharpBuildManifest.cpp CSharpMetadataDiagnostics.cpp CSharpMetadataPathPolicyWin32.cpp CSharpMetadataWorkerWin32.cpp VulkanSurfaceFormatProbe.cpp)
target_compile_features(astro_editor PRIVATE cxx_std_20)
set_target_properties(astro_editor PROPERTIES CXX_EXTENSIONS OFF)
set_property(TARGET astro_editor APPEND PROPERTY LINK_DEPENDS
    "${PROJECT_SOURCE_DIR}/CMakeLists.txt"
    "${PROJECT_SOURCE_DIR}/editor/CMakeLists.txt"
    "${PROJECT_SOURCE_DIR}/cmake/AstroEditorPlatform.cmake"
    "${PROJECT_SOURCE_DIR}/cmake/AstroStackGraphicsDependencies.cmake"
    "${PROJECT_SOURCE_DIR}/samples/stack_spike/CMakeLists.txt"
    "${PROJECT_SOURCE_DIR}/samples/stack_spike/WindowsTargets.cmake"
    "${PROJECT_SOURCE_DIR}/samples/stack_spike/LinuxTargets.cmake"
    "${PROJECT_SOURCE_DIR}/editor/EditorExecutablePath.hpp"
    "${PROJECT_SOURCE_DIR}/editor/EditorExecutablePathWin32.cpp"
    "${PROJECT_SOURCE_DIR}/editor/CSharpProjectBuild.hpp"
    "${PROJECT_SOURCE_DIR}/editor/CSharpProjectBuildWin32.cpp"
    "${PROJECT_SOURCE_DIR}/editor/CSharpMetadataWorkerWin32.hpp"
    "${PROJECT_SOURCE_DIR}/editor/CSharpMetadataWorkerWin32.cpp"
    "${PROJECT_SOURCE_DIR}/editor/CSharpMetadataWorker.hpp"
    "${PROJECT_SOURCE_DIR}/editor/CSharpMetadataPathPolicy.hpp"
    "${PROJECT_SOURCE_DIR}/editor/CSharpMetadataPathPolicyWin32.cpp")
include("${PROJECT_SOURCE_DIR}/cmake/AstroEditorPlatform.cmake")
astro_configure_editor_platform(astro_editor)
file(TO_CMAKE_PATH "${PROJECT_SOURCE_DIR}" _astro_editor_repository_root)
target_compile_definitions(astro_editor PRIVATE "ASTRO_EDITOR_REPOSITORY_ROOT=\"${_astro_editor_repository_root}\"")
target_compile_definitions(astro_editor PRIVATE BX_CONFIG_DEBUG=$<IF:$<CONFIG:Debug>,1,0>)
if(WIN32 AND MSVC)
    target_compile_definitions(astro_editor PRIVATE
        ASTRO_EDITOR_HAS_NATIVE_PROCESS_SERVICE=1
        ASTRO_EDITOR_HAS_RESTRICTED_METADATA_WORKER=1
        ASTRO_EDITOR_HAS_APPCONTAINER_JOB_BENCHMARK=1
        ASTRO_EDITOR_HAS_CSHARP_METADATA_WORKER=1
        ASTRO_EDITOR_HAS_CSHARP_METADATA_PATH_POLICY=1)
endif()
target_include_directories(astro_editor PRIVATE
    "${imgui}" "${imgui}/backends"
    "${ASTRO_SPIKE_DEPS}/bgfx/include" "${ASTRO_SPIKE_DEPS}/bgfx/3rdparty/khronos/vulkan-local"
    "${ASTRO_SPIKE_DEPS}/bx/include"
    "${ASTRO_SPIKE_DEPS}/bgfx/examples/common/imgui")
target_link_libraries(astro_editor PRIVATE astro_ai_editor astro_ai_optimization_review astro_core astro_scene astro_scene_render2d astro_visual_logic astro_ui_editor astro_runtime_session astro_runtime_animation astro_runtime_camera astro_runtime_sdl_input astro_save_editor spike_imgui spike_bgfx spike_bimg spike_bx)
if(WIN32 AND ASTRO_PWSH_EXECUTABLE AND (ASTRO_GIT_EXECUTABLE OR ASTRO_CANDIDATE_SNAPSHOT_MANIFEST))
    set(_astro_optimization_provenance_script
        "${PROJECT_SOURCE_DIR}/scripts/write-optimization-build-provenance.ps1")
    set_property(TARGET astro_editor APPEND PROPERTY LINK_DEPENDS "${_astro_optimization_provenance_script}")
    set(_astro_optimization_provenance_args
        -SourceRoot "${PROJECT_SOURCE_DIR}"
        -BuildDirectory "${PROJECT_BINARY_DIR}"
        -Executable "$<TARGET_FILE:astro_editor>"
        -Configuration "$<CONFIG>")
    if(ASTRO_CANDIDATE_SNAPSHOT_MANIFEST)
        list(APPEND _astro_optimization_provenance_args
            -CandidateSnapshotManifest "${ASTRO_CANDIDATE_SNAPSHOT_MANIFEST}")
    else()
        list(APPEND _astro_optimization_provenance_args -GitExecutable "${ASTRO_GIT_EXECUTABLE}")
    endif()
    add_custom_command(TARGET astro_editor POST_BUILD
        COMMAND "${ASTRO_PWSH_EXECUTABLE}" -NoLogo -NoProfile -File
            "${_astro_optimization_provenance_script}"
            ${_astro_optimization_provenance_args}
        VERBATIM)
endif()
if(TARGET astro_gltf)
    if(WIN32)
    set(_astro_editor_3d_shader_source "${ASTRO_SPIKE_DEPS}/bgfx/examples/runtime/shaders/dxbc")
    foreach(_astro_editor_3d_shader IN ITEMS vs_cubes.bin vs_stencil_texture.bin)
        if(NOT EXISTS "${_astro_editor_3d_shader_source}/${_astro_editor_3d_shader}")
            message(FATAL_ERROR "Editor 3D Scene View requires cached bgfx shader ${_astro_editor_3d_shader}")
        endif()
    endforeach()
    set(_astro_shaderc "${ASTRO_SPIKE_DEPS}/bgfx/.build/win64_vs2022/bin/shadercRelease.exe")
    if(NOT EXISTS "${_astro_shaderc}")
        set(_astro_shaderc "${ASTRO_SPIKE_DEPS}/bgfx/.build/win64_vs2022/bin/shaderc.exe")
    endif()
    if(NOT EXISTS "${_astro_shaderc}")
        message(FATAL_ERROR "Editor alpha shaders need local BGFX shaderc. Generate BGFX tool projects with `genie --with-tools vs2022` in ${ASTRO_SPIKE_DEPS}/bgfx and build shaderc.vcxproj Release|x64.")
    endif()
    set(_astro_scene_shader_output_dir "${CMAKE_CURRENT_BINARY_DIR}/shaders")
    set(_astro_vulkan_shader_output_dir "${_astro_scene_shader_output_dir}/vulkan")
    set(_astro_scene_shader_outputs
        "${_astro_scene_shader_output_dir}/fs_scene_color.bin"
        "${_astro_scene_shader_output_dir}/fs_scene_textured.bin"
        "${_astro_scene_shader_output_dir}/vs_scene_lit_color.bin"
        "${_astro_scene_shader_output_dir}/fs_scene_lit_color.bin"
        "${_astro_scene_shader_output_dir}/vs_scene_lit_textured.bin"
        "${_astro_scene_shader_output_dir}/fs_scene_lit_textured.bin"
        "${_astro_vulkan_shader_output_dir}/fs_scene_color.bin"
        "${_astro_vulkan_shader_output_dir}/fs_scene_textured.bin"
        "${_astro_vulkan_shader_output_dir}/vs_scene_lit_color.bin"
        "${_astro_vulkan_shader_output_dir}/fs_scene_lit_color.bin"
        "${_astro_vulkan_shader_output_dir}/vs_scene_lit_textured.bin"
        "${_astro_vulkan_shader_output_dir}/fs_scene_lit_textured.bin"
        "${_astro_vulkan_shader_output_dir}/vs_ocornut_imgui.bin"
        "${_astro_vulkan_shader_output_dir}/fs_ocornut_imgui.bin"
        "${_astro_vulkan_shader_output_dir}/vs_cubes.bin"
        "${_astro_vulkan_shader_output_dir}/vs_stencil_texture.bin")
    add_custom_command(OUTPUT ${_astro_scene_shader_outputs}
        COMMAND "${CMAKE_COMMAND}" -E make_directory "${_astro_scene_shader_output_dir}"
        COMMAND "${CMAKE_COMMAND}" -E make_directory "${_astro_vulkan_shader_output_dir}"
        COMMAND "${_astro_shaderc}" -f "${CMAKE_CURRENT_SOURCE_DIR}/shaders/scene_color.sc"
            -o "${_astro_scene_shader_output_dir}/fs_scene_color.bin" --type fragment
            --platform windows -p s_5_0 --varyingdef "${CMAKE_CURRENT_SOURCE_DIR}/shaders/scene_color.varying.def.sc"
            -i "${ASTRO_SPIKE_DEPS}/bgfx/src" -i "${ASTRO_SPIKE_DEPS}/bgfx/examples/common"
        COMMAND "${_astro_shaderc}" -f "${CMAKE_CURRENT_SOURCE_DIR}/shaders/scene_textured.sc"
            -o "${_astro_scene_shader_output_dir}/fs_scene_textured.bin" --type fragment
            --platform windows -p s_5_0 --varyingdef "${CMAKE_CURRENT_SOURCE_DIR}/shaders/scene_textured.varying.def.sc"
            -i "${ASTRO_SPIKE_DEPS}/bgfx/src" -i "${ASTRO_SPIKE_DEPS}/bgfx/examples/common"
        COMMAND "${_astro_shaderc}" -f "${CMAKE_CURRENT_SOURCE_DIR}/shaders/scene_lit_color.vs.sc"
            -o "${_astro_scene_shader_output_dir}/vs_scene_lit_color.bin" --type vertex
            --platform windows -p s_5_0 --varyingdef "${CMAKE_CURRENT_SOURCE_DIR}/shaders/scene_lit_color.varying.def.sc"
            -i "${ASTRO_SPIKE_DEPS}/bgfx/src"
        COMMAND "${_astro_shaderc}" -f "${CMAKE_CURRENT_SOURCE_DIR}/shaders/scene_lit_color.fs.sc"
            -o "${_astro_scene_shader_output_dir}/fs_scene_lit_color.bin" --type fragment
            --platform windows -p s_5_0 --varyingdef "${CMAKE_CURRENT_SOURCE_DIR}/shaders/scene_lit_color.varying.def.sc"
            -i "${ASTRO_SPIKE_DEPS}/bgfx/src"
        COMMAND "${_astro_shaderc}" -f "${CMAKE_CURRENT_SOURCE_DIR}/shaders/scene_lit_textured.vs.sc"
            -o "${_astro_scene_shader_output_dir}/vs_scene_lit_textured.bin" --type vertex
            --platform windows -p s_5_0 --varyingdef "${CMAKE_CURRENT_SOURCE_DIR}/shaders/scene_lit_textured.varying.def.sc"
            -i "${ASTRO_SPIKE_DEPS}/bgfx/src"
        COMMAND "${_astro_shaderc}" -f "${CMAKE_CURRENT_SOURCE_DIR}/shaders/scene_lit_textured.fs.sc"
            -o "${_astro_scene_shader_output_dir}/fs_scene_lit_textured.bin" --type fragment
            --platform windows -p s_5_0 --varyingdef "${CMAKE_CURRENT_SOURCE_DIR}/shaders/scene_lit_textured.varying.def.sc"
            -i "${ASTRO_SPIKE_DEPS}/bgfx/src"
        COMMAND "${_astro_shaderc}" -f "${CMAKE_CURRENT_SOURCE_DIR}/shaders/scene_color.sc"
            -o "${_astro_vulkan_shader_output_dir}/fs_scene_color.bin" --type fragment
            --platform windows -p spirv --varyingdef "${CMAKE_CURRENT_SOURCE_DIR}/shaders/scene_color.varying.def.sc"
            -i "${ASTRO_SPIKE_DEPS}/bgfx/src" -i "${ASTRO_SPIKE_DEPS}/bgfx/examples/common"
        COMMAND "${_astro_shaderc}" -f "${CMAKE_CURRENT_SOURCE_DIR}/shaders/scene_textured.sc"
            -o "${_astro_vulkan_shader_output_dir}/fs_scene_textured.bin" --type fragment
            --platform windows -p spirv --varyingdef "${CMAKE_CURRENT_SOURCE_DIR}/shaders/scene_textured.varying.def.sc"
            -i "${ASTRO_SPIKE_DEPS}/bgfx/src" -i "${ASTRO_SPIKE_DEPS}/bgfx/examples/common"
        COMMAND "${_astro_shaderc}" -f "${CMAKE_CURRENT_SOURCE_DIR}/shaders/scene_lit_color.vs.sc"
            -o "${_astro_vulkan_shader_output_dir}/vs_scene_lit_color.bin" --type vertex
            --platform windows -p spirv --varyingdef "${CMAKE_CURRENT_SOURCE_DIR}/shaders/scene_lit_color.varying.def.sc"
            -i "${ASTRO_SPIKE_DEPS}/bgfx/src"
        COMMAND "${_astro_shaderc}" -f "${CMAKE_CURRENT_SOURCE_DIR}/shaders/scene_lit_color.fs.sc"
            -o "${_astro_vulkan_shader_output_dir}/fs_scene_lit_color.bin" --type fragment
            --platform windows -p spirv --varyingdef "${CMAKE_CURRENT_SOURCE_DIR}/shaders/scene_lit_color.varying.def.sc"
            -i "${ASTRO_SPIKE_DEPS}/bgfx/src"
        COMMAND "${_astro_shaderc}" -f "${CMAKE_CURRENT_SOURCE_DIR}/shaders/scene_lit_textured.vs.sc"
            -o "${_astro_vulkan_shader_output_dir}/vs_scene_lit_textured.bin" --type vertex
            --platform windows -p spirv --varyingdef "${CMAKE_CURRENT_SOURCE_DIR}/shaders/scene_lit_textured.varying.def.sc"
            -i "${ASTRO_SPIKE_DEPS}/bgfx/src"
        COMMAND "${_astro_shaderc}" -f "${CMAKE_CURRENT_SOURCE_DIR}/shaders/scene_lit_textured.fs.sc"
            -o "${_astro_vulkan_shader_output_dir}/fs_scene_lit_textured.bin" --type fragment
            --platform windows -p spirv --varyingdef "${CMAKE_CURRENT_SOURCE_DIR}/shaders/scene_lit_textured.varying.def.sc"
            -i "${ASTRO_SPIKE_DEPS}/bgfx/src"
        COMMAND "${_astro_shaderc}" -f "${ASTRO_SPIKE_DEPS}/bgfx/examples/common/imgui/vs_ocornut_imgui.sc"
            -o "${_astro_vulkan_shader_output_dir}/vs_ocornut_imgui.bin" --type vertex
            --platform windows -p spirv --varyingdef "${ASTRO_SPIKE_DEPS}/bgfx/examples/common/imgui/varying.def.sc"
            -i "${ASTRO_SPIKE_DEPS}/bgfx/src" -i "${ASTRO_SPIKE_DEPS}/bgfx/examples/common"
        COMMAND "${_astro_shaderc}" -f "${ASTRO_SPIKE_DEPS}/bgfx/examples/common/imgui/fs_ocornut_imgui.sc"
            -o "${_astro_vulkan_shader_output_dir}/fs_ocornut_imgui.bin" --type fragment
            --platform windows -p spirv --varyingdef "${ASTRO_SPIKE_DEPS}/bgfx/examples/common/imgui/varying.def.sc"
            -i "${ASTRO_SPIKE_DEPS}/bgfx/src" -i "${ASTRO_SPIKE_DEPS}/bgfx/examples/common"
        COMMAND "${_astro_shaderc}" -f "${ASTRO_SPIKE_DEPS}/bgfx/examples/01-cubes/vs_cubes.sc"
            -o "${_astro_vulkan_shader_output_dir}/vs_cubes.bin" --type vertex
            --platform windows -p spirv --varyingdef "${ASTRO_SPIKE_DEPS}/bgfx/examples/01-cubes/varying.def.sc"
            -i "${ASTRO_SPIKE_DEPS}/bgfx/src" -i "${ASTRO_SPIKE_DEPS}/bgfx/examples/common"
        COMMAND "${_astro_shaderc}" -f "${ASTRO_SPIKE_DEPS}/bgfx/examples/13-stencil/vs_stencil_texture.sc"
            -o "${_astro_vulkan_shader_output_dir}/vs_stencil_texture.bin" --type vertex
            --platform windows -p spirv --varyingdef "${ASTRO_SPIKE_DEPS}/bgfx/examples/13-stencil/varying.def.sc"
            -i "${ASTRO_SPIKE_DEPS}/bgfx/src" -i "${ASTRO_SPIKE_DEPS}/bgfx/examples/common"
        DEPENDS
            shaders/scene_color.sc shaders/scene_textured.sc
            shaders/scene_color.varying.def.sc shaders/scene_textured.varying.def.sc
            shaders/scene_lit_color.vs.sc shaders/scene_lit_color.fs.sc shaders/scene_lit_color.varying.def.sc
            shaders/scene_lit_textured.vs.sc shaders/scene_lit_textured.fs.sc shaders/scene_lit_textured.varying.def.sc
            "${ASTRO_SPIKE_DEPS}/bgfx/examples/common/imgui/vs_ocornut_imgui.sc"
            "${ASTRO_SPIKE_DEPS}/bgfx/examples/common/imgui/fs_ocornut_imgui.sc"
            "${ASTRO_SPIKE_DEPS}/bgfx/examples/common/imgui/varying.def.sc"
            "${ASTRO_SPIKE_DEPS}/bgfx/examples/01-cubes/vs_cubes.sc"
            "${ASTRO_SPIKE_DEPS}/bgfx/examples/01-cubes/varying.def.sc"
            "${ASTRO_SPIKE_DEPS}/bgfx/examples/13-stencil/vs_stencil_texture.sc"
            "${ASTRO_SPIKE_DEPS}/bgfx/examples/13-stencil/varying.def.sc"
            "${ASTRO_SPIKE_DEPS}/bgfx/src/bgfx_shader.sh"
            "${ASTRO_SPIKE_DEPS}/bgfx/examples/common/shaderlib.sh"
            "${_astro_shaderc}"
        VERBATIM)
    add_custom_target(astro_editor_scene_view_shaders DEPENDS ${_astro_scene_shader_outputs})
    elseif(CMAKE_SYSTEM_NAME STREQUAL "Linux")
        set(_astro_shaderc "${ASTRO_SPIKE_DEPS}/bgfx/.build/linux64_gcc/bin/shadercRelease")
        include("${PROJECT_SOURCE_DIR}/cmake/AstroEditorShaderTargets.cmake")
        astro_add_editor_vulkan_shaders(astro_editor_scene_view_shaders "${_astro_shaderc}"
            "${CMAKE_CURRENT_SOURCE_DIR}/shaders" "${ASTRO_SPIKE_DEPS}/bgfx"
            "${CMAKE_CURRENT_BINARY_DIR}/shaders")
    else()
        message(FATAL_ERROR "Editor Scene View shaders are configured only for Windows and Linux Vulkan")
    endif()
    add_dependencies(astro_editor astro_editor_scene_view_shaders)
    target_sources(astro_editor PRIVATE SceneViewCamera3D.cpp SceneCameraPose.cpp)
    target_link_libraries(astro_editor PRIVATE astro_gltf astro_runtime_render3d astro_scene_render3d astro_runtime_sdl_wic_image)
    target_compile_definitions(astro_editor PRIVATE ASTRO_EDITOR_HAS_RENDER3D_SCENE_VIEW=1
        "ASTRO_EDITOR_3D_SHADER_DIR=\"${CMAKE_CURRENT_BINARY_DIR}/shaders\""
        "ASTRO_EDITOR_RENDER3D_FIXTURE_DIR=\"${PROJECT_SOURCE_DIR}/tests/fixtures/render3d_scene_project\"")
    if(WIN32)
        add_custom_command(TARGET astro_editor POST_BUILD
            COMMAND "${CMAKE_COMMAND}" -E make_directory "${CMAKE_CURRENT_BINARY_DIR}/shaders"
            COMMAND "${CMAKE_COMMAND}" -E copy_if_different "${_astro_editor_3d_shader_source}/vs_cubes.bin" "${CMAKE_CURRENT_BINARY_DIR}/shaders/vs_cubes.bin"
            COMMAND "${CMAKE_COMMAND}" -E copy_if_different "${_astro_editor_3d_shader_source}/fs_cubes.bin" "${CMAKE_CURRENT_BINARY_DIR}/shaders/fs_cubes.bin"
            COMMAND "${CMAKE_COMMAND}" -E copy_if_different "${_astro_editor_3d_shader_source}/vs_stencil_texture.bin" "${CMAKE_CURRENT_BINARY_DIR}/shaders/vs_stencil_texture.bin"
            VERBATIM)
    endif()
    if(BUILD_TESTING)
        add_test(NAME editor.bgfx.backend.default.smoke COMMAND astro_editor --smoke-bgfx-backend)
        set_tests_properties(editor.bgfx.backend.default.smoke PROPERTIES
            TIMEOUT 45 LABELS "smoke;editor;graphics;renderer" RUN_SERIAL TRUE
            WORKING_DIRECTORY "${PROJECT_BINARY_DIR}")
        add_test(NAME editor.bgfx.backend.vulkan.smoke COMMAND astro_editor --smoke-bgfx-vulkan)
        set_tests_properties(editor.bgfx.backend.vulkan.smoke PROPERTIES
            TIMEOUT 45 LABELS "smoke;editor;graphics;renderer;vulkan" RUN_SERIAL TRUE
            SKIP_RETURN_CODE 77 WORKING_DIRECTORY "${PROJECT_BINARY_DIR}")
        add_test(NAME editor.bgfx.vulkan.scene_view.material.smoke
            COMMAND "${CMAKE_COMMAND}" -DAPP=$<TARGET_FILE:astro_editor>
                -DWORK_DIR=${PROJECT_BINARY_DIR}/tests/bgfx-backend-material-compare
                -P "${PROJECT_SOURCE_DIR}/tests/smoke/editor_bgfx_backend_material_compare.cmake")
        set_tests_properties(editor.bgfx.vulkan.scene_view.material.smoke PROPERTIES
            TIMEOUT 90 LABELS "smoke;editor;graphics;render3d;material;vulkan" RUN_SERIAL TRUE
            SKIP_RETURN_CODE 77 WORKING_DIRECTORY "${PROJECT_BINARY_DIR}"
            SKIP_REGULAR_EXPRESSION "VULKAN_BACKEND_UNAVAILABLE"
            ENVIRONMENT "ASTRO_EDITOR_SCREENSHOT_OUTPUT=${PROJECT_BINARY_DIR}/tests/editor-vulkan-scene-view-material.tga")
    endif()
endif()
if(TARGET astro_runtime_bgfx_scene3d)
    target_link_libraries(astro_editor PRIVATE astro_runtime_bgfx_scene3d)
    target_compile_definitions(astro_editor PRIVATE ASTRO_EDITOR_HAS_RUNTIME_BGFX_3D=1)
endif()
if(ASTRO_DOTNET_ROOT)
    file(TO_CMAKE_PATH "${ASTRO_DOTNET_ROOT}" _astro_editor_dotnet_root)
    target_compile_definitions(astro_editor PRIVATE "ASTRO_EDITOR_DOTNET_ROOT=\"${_astro_editor_dotnet_root}\"")
endif()
if(ASTRO_BUILD_CSHARP_RUNTIME AND ASTRO_DOTNET_ROOT)
    if(NOT TARGET astro_csharp_metadata_validator)
        add_subdirectory("${PROJECT_SOURCE_DIR}/tools/csharp/metadata-validator"
            "${CMAKE_BINARY_DIR}/tools/csharp/metadata-validator")
    endif()
    if(BUILD_TESTING AND TARGET astro_appcontainer_native_process_probe)
        add_dependencies(astro_csharp_metadata_validator astro_appcontainer_native_process_probe)
    endif()
    file(TO_CMAKE_PATH "${CMAKE_BINARY_DIR}/tools/csharp/metadata-validator/publish/AstroEngine.CSharpMetadataValidator.dll"
        _astro_metadata_validator_dll)
    target_compile_definitions(astro_editor PRIVATE
        "ASTRO_EDITOR_METADATA_VALIDATOR_DLL=\"${_astro_metadata_validator_dll}\"")
    add_dependencies(astro_editor astro_csharp_metadata_validator)
    if(TARGET astro_csharp_sandbox_game_test_worker)
        target_sources(astro_editor PRIVATE CSharpSandboxGameTest.cpp)
        target_compile_definitions(astro_editor PRIVATE
            "ASTRO_EDITOR_CSHARP_SANDBOX_WORKER=\"$<TARGET_FILE:astro_csharp_sandbox_game_test_worker>\"")
        add_dependencies(astro_editor astro_csharp_sandbox_game_test_worker)

        if(TARGET astro_csharp_script_sample)
            file(TO_CMAKE_PATH "${CMAKE_BINARY_DIR}/engine/runtime/csharp_sample/managed/AstroEngine.CSharpSample.dll"
                _astro_csharp_visual_assembly)
            file(TO_CMAKE_PATH "${CMAKE_BINARY_DIR}/engine/runtime/csharp_sample/managed/AstroEngine.CSharpSample.runtimeconfig.json"
                _astro_csharp_visual_runtimeconfig)
            file(TO_CMAKE_PATH "${CMAKE_BINARY_DIR}/engine/runtime/csharp_sample/managed/AstroEngine.CSharpSample.Dependency.dll"
                _astro_csharp_visual_sidecar)
            file(TO_CMAKE_PATH "${PROJECT_SOURCE_DIR}/samples/csharp_runtime/SceneMotion.cs"
                _astro_csharp_visual_source)
            target_compile_definitions(astro_editor PRIVATE ASTRO_EDITOR_CSHARP_VISUAL_SMOKE=1
                "ASTRO_EDITOR_CSHARP_VISUAL_ASSEMBLY=\"${_astro_csharp_visual_assembly}\""
                "ASTRO_EDITOR_CSHARP_VISUAL_RUNTIMECONFIG=\"${_astro_csharp_visual_runtimeconfig}\""
                "ASTRO_EDITOR_CSHARP_VISUAL_SIDECAR=\"${_astro_csharp_visual_sidecar}\""
                "ASTRO_EDITOR_CSHARP_VISUAL_SOURCE=\"${_astro_csharp_visual_source}\"")
            add_dependencies(astro_editor astro_csharp_script_sample)
        endif()

        if(BUILD_TESTING)
            add_executable(astro_csharp_game_test_runner_tests
                "${PROJECT_SOURCE_DIR}/tests/integration/ai/CSharpSandboxGameTestRunnerTests.cpp"
                CSharpSandboxGameTest.cpp CSharpPlayApproval.cpp CSharpBuildManifest.cpp)
            target_include_directories(astro_csharp_game_test_runner_tests PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}")
            target_link_libraries(astro_csharp_game_test_runner_tests PRIVATE
                astro_ai_game_tester astro_assets astro_scene)
            target_compile_features(astro_csharp_game_test_runner_tests PRIVATE cxx_std_20)
            target_compile_options(astro_csharp_game_test_runner_tests PRIVATE /W4 /EHsc /utf-8 /Zc:__cplusplus)
            add_dependencies(astro_csharp_game_test_runner_tests
                astro_csharp_script_sample astro_csharp_metadata_validator astro_csharp_sandbox_game_test_worker)
            add_test(NAME ai.csharp_game_test_suite.integration
                COMMAND astro_csharp_game_test_runner_tests
                    "${ASTRO_DOTNET_ROOT}"
                    "${_astro_metadata_validator_dll}"
                    "$<TARGET_FILE:astro_csharp_sandbox_game_test_worker>"
                    "${PROJECT_BINARY_DIR}/engine/runtime/csharp_sample/managed/AstroEngine.CSharpSample.dll"
                    "${PROJECT_BINARY_DIR}/engine/runtime/csharp_sample/managed/AstroEngine.CSharpSample.runtimeconfig.json"
                    "${PROJECT_SOURCE_DIR}/samples/csharp_runtime/SceneMotion.cs"
                    "${PROJECT_BINARY_DIR}/engine/runtime/csharp_sample/managed/AstroEngine.CSharpSample.Dependency.dll")
            set_tests_properties(ai.csharp_game_test_suite.integration PROPERTIES
                LABELS "integration;ai;game-test;csharp;security" TIMEOUT 90 RUN_SERIAL TRUE)
        endif()
    endif()
endif()
if(TARGET astro_runtime_csharp)
    target_link_libraries(astro_editor PRIVATE astro_runtime_csharp)
    target_compile_definitions(astro_editor PRIVATE
        ASTRO_EDITOR_HAS_CSHARP_RUNTIME=1
    )
endif()
if(TARGET astro_runtime_puzzle)
    target_link_libraries(astro_editor PRIVATE astro_runtime_puzzle)
    target_compile_definitions(astro_editor PRIVATE ASTRO_EDITOR_HAS_PUZZLE_RUNTIME=1)
endif()
if(TARGET astro_ai_game_tester)
    target_link_libraries(astro_editor PRIVATE astro_ai_game_tester)
    target_compile_definitions(astro_editor PRIVATE ASTRO_EDITOR_HAS_AI_GAME_TESTER=1)
endif()
if(TARGET astro_ai_runtime_tester)
    target_link_libraries(astro_editor PRIVATE astro_ai_runtime_tester)
    target_compile_definitions(astro_editor PRIVATE ASTRO_EDITOR_HAS_AI_RUNTIME_TESTER=1)
endif()
if(TARGET astro_ai_save_tester)
    target_link_libraries(astro_editor PRIVATE astro_ai_save_tester)
    target_compile_definitions(astro_editor PRIVATE ASTRO_EDITOR_HAS_AI_SAVE_TESTER=1)
endif()
if(TARGET astro_runtime_puzzle_save)
    target_link_libraries(astro_editor PRIVATE astro_runtime_puzzle_save)
    target_compile_definitions(astro_editor PRIVATE ASTRO_EDITOR_HAS_PUZZLE_SAVE=1)
endif()
if(BUILD_TESTING)
    add_executable(astro_editor_native_process_capabilities_tests
        ../tests/unit/editor/EditorNativeProcessCapabilitiesTests.cpp)
    target_include_directories(astro_editor_native_process_capabilities_tests PRIVATE .)
    target_compile_features(astro_editor_native_process_capabilities_tests PRIVATE cxx_std_20)
    if(MSVC)
        target_compile_options(astro_editor_native_process_capabilities_tests PRIVATE /W4 /permissive- /Zc:__cplusplus /utf-8)
    else()
        target_compile_options(astro_editor_native_process_capabilities_tests PRIVATE -Wall -Wextra -Wpedantic)
    endif()
    add_test(NAME editor.native_process_capabilities.unit COMMAND astro_editor_native_process_capabilities_tests)
    set_tests_properties(editor.native_process_capabilities.unit PROPERTIES LABELS "unit;editor;platform;process;security" TIMEOUT 15)

    add_executable(astro_editor_executable_path_tests
        ../tests/unit/editor/EditorExecutablePathTests.cpp EditorExecutablePathWin32.cpp)
    target_link_libraries(astro_editor_executable_path_tests PRIVATE astro_core)
    target_include_directories(astro_editor_executable_path_tests PRIVATE .)
    target_compile_features(astro_editor_executable_path_tests PRIVATE cxx_std_20)
    if(MSVC)
        target_compile_options(astro_editor_executable_path_tests PRIVATE /W4 /permissive- /Zc:__cplusplus /utf-8)
    else()
        target_compile_options(astro_editor_executable_path_tests PRIVATE -Wall -Wextra -Wpedantic)
    endif()
    add_test(NAME editor.executable_path.unit COMMAND astro_editor_executable_path_tests)
    set_tests_properties(editor.executable_path.unit PROPERTIES LABELS "unit;editor;platform;windows" TIMEOUT 15)

    add_executable(astro_editor_csharp_project_build_process_tests
        ../tests/unit/editor/CSharpProjectBuildWin32Tests.cpp CSharpProjectBuildWin32.cpp)
    target_include_directories(astro_editor_csharp_project_build_process_tests PRIVATE .)
    target_compile_features(astro_editor_csharp_project_build_process_tests PRIVATE cxx_std_20)
    if(MSVC)
        target_compile_options(astro_editor_csharp_project_build_process_tests PRIVATE /W4 /permissive- /Zc:__cplusplus /utf-8)
    else()
        target_compile_options(astro_editor_csharp_project_build_process_tests PRIVATE -Wall -Wextra -Wpedantic)
    endif()
    add_test(NAME editor.csharp_project_build_process.unit COMMAND astro_editor_csharp_project_build_process_tests)
    set_tests_properties(editor.csharp_project_build_process.unit PROPERTIES
        LABELS "unit;editor;platform;windows;csharp;process" TIMEOUT 30 RUN_SERIAL TRUE)

    add_executable(astro_editor_asset_browser_tests
        ../tests/unit/editor/AssetBrowserModelTests.cpp AssetBrowserModel.cpp)
    target_link_libraries(astro_editor_asset_browser_tests PRIVATE astro_assets)
    target_include_directories(astro_editor_asset_browser_tests PRIVATE .)
    target_compile_definitions(astro_editor_asset_browser_tests PRIVATE
        "ASTRO_EDITOR_ASSET_BROWSER_FIXTURE_DIR=\"${PROJECT_SOURCE_DIR}/tests/fixtures/render3d_scene_project\"")
    target_compile_features(astro_editor_asset_browser_tests PRIVATE cxx_std_20)
    if(MSVC)
        target_compile_options(astro_editor_asset_browser_tests PRIVATE /W4 /permissive- /Zc:__cplusplus /utf-8)
    else()
        target_compile_options(astro_editor_asset_browser_tests PRIVATE -Wall -Wextra -Wpedantic)
    endif()
    add_test(NAME editor.asset_browser.model.unit COMMAND astro_editor_asset_browser_tests)
    set_tests_properties(editor.asset_browser.model.unit PROPERTIES LABELS "unit;editor;assets" TIMEOUT 15)

    add_executable(astro_editor_ui_scale_policy_tests
        ../tests/unit/editor/EditorUiScalePolicyTests.cpp EditorUiScalePolicy.cpp)
    target_link_libraries(astro_editor_ui_scale_policy_tests PRIVATE spike_imgui)
    target_include_directories(astro_editor_ui_scale_policy_tests PRIVATE .)
    target_compile_features(astro_editor_ui_scale_policy_tests PRIVATE cxx_std_20)
    if(MSVC)
        target_compile_options(astro_editor_ui_scale_policy_tests PRIVATE /W4 /permissive- /Zc:__cplusplus /utf-8)
    else()
        target_compile_options(astro_editor_ui_scale_policy_tests PRIVATE -Wall -Wextra -Wpedantic)
    endif()
    add_test(NAME editor.ui_scale_policy.unit COMMAND astro_editor_ui_scale_policy_tests)
    set_tests_properties(editor.ui_scale_policy.unit PROPERTIES LABELS "unit;editor;window" TIMEOUT 15)

    add_executable(astro_editor_workspace_layout_policy_tests
        ../tests/unit/editor/EditorWorkspaceLayoutPolicyTests.cpp EditorWorkspaceLayoutPolicy.cpp)
    target_include_directories(astro_editor_workspace_layout_policy_tests PRIVATE .)
    target_compile_features(astro_editor_workspace_layout_policy_tests PRIVATE cxx_std_20)
    if(MSVC)
        target_compile_options(astro_editor_workspace_layout_policy_tests PRIVATE /W4 /permissive- /Zc:__cplusplus /utf-8)
    else()
        target_compile_options(astro_editor_workspace_layout_policy_tests PRIVATE -Wall -Wextra -Wpedantic)
    endif()
    add_test(NAME editor.workspace_layout_policy.unit COMMAND astro_editor_workspace_layout_policy_tests)
    set_tests_properties(editor.workspace_layout_policy.unit PROPERTIES LABELS "unit;editor;window" TIMEOUT 15)

    if(TARGET astro_gltf)
        add_executable(astro_editor_scene_camera_pose_tests
            ../tests/unit/editor/SceneCameraPoseTests.cpp SceneCameraPose.cpp)
        target_link_libraries(astro_editor_scene_camera_pose_tests PRIVATE astro_scene astro_runtime_render3d astro_scene_render3d spike_bx)
        target_include_directories(astro_editor_scene_camera_pose_tests PRIVATE . "${ASTRO_SPIKE_DEPS}/bx/include")
        target_compile_definitions(astro_editor_scene_camera_pose_tests PRIVATE
            BX_CONFIG_DEBUG=$<IF:$<CONFIG:Debug>,1,0>)
        target_compile_features(astro_editor_scene_camera_pose_tests PRIVATE cxx_std_20)
        if(MSVC)
            target_compile_options(astro_editor_scene_camera_pose_tests PRIVATE /W4 /permissive- /Zc:__cplusplus /Zc:preprocessor /utf-8)
        else()
            target_compile_options(astro_editor_scene_camera_pose_tests PRIVATE -Wall -Wextra -Wpedantic)
        endif()
        add_test(NAME editor.scene_camera_pose.unit COMMAND astro_editor_scene_camera_pose_tests)
        set_tests_properties(editor.scene_camera_pose.unit PROPERTIES LABELS "unit;editor;camera;3d" TIMEOUT 15)

        add_test(NAME editor.scene_view3d.benchmark.smoke
            COMMAND "${CMAKE_COMMAND}" -DAPP=$<TARGET_FILE:astro_editor>
                -P "${PROJECT_SOURCE_DIR}/tests/smoke/editor_3d_benchmark.cmake")
        set_tests_properties(editor.scene_view3d.benchmark.smoke PROPERTIES
            TIMEOUT 180 LABELS "smoke;editor;performance;3d" RUN_SERIAL TRUE)

        if(WIN32)
            if(ASTRO_PWSH_EXECUTABLE)
                add_test(NAME ai.native_candidate_binding.integration
                    COMMAND "${ASTRO_PWSH_EXECUTABLE}" -NoProfile -File
                        "${PROJECT_SOURCE_DIR}/tests/integration/runtime/NativeCandidateBindingTests.ps1")
                set_tests_properties(ai.native_candidate_binding.integration PROPERTIES
                    TIMEOUT 15 LABELS "integration;ai;optimization;security;serialization")
            endif()
            if(ASTRO_PWSH_EXECUTABLE AND ASTRO_DOTNET_ROOT)
                add_test(NAME editor.native_editor_appcontainer_benchmark.integration
                    COMMAND "${ASTRO_PWSH_EXECUTABLE}" -NoProfile -File
                        "${PROJECT_SOURCE_DIR}/tests/integration/runtime/NativeEditorBenchmarkTests.ps1"
                        -RepositoryRoot "${PROJECT_SOURCE_DIR}"
                        -DotnetRoot "${ASTRO_DOTNET_ROOT}"
                        -ValidatorProject "${PROJECT_SOURCE_DIR}/tools/csharp/metadata-validator/AstroEngine.CSharpMetadataValidator.csproj"
                        -WorkParent "${PROJECT_BINARY_DIR}/tests/native-editor-appcontainer-benchmark"
                        -EditorExecutable "$<TARGET_FILE:astro_editor>"
                        -Fixture "${PROJECT_SOURCE_DIR}/tests/fixtures/render3d_scene_project/Assets/Models/triangle.gltf")
                set_tests_properties(editor.native_editor_appcontainer_benchmark.integration PROPERTIES
                    TIMEOUT 150 LABELS "integration;ai;optimization;security;appcontainer;performance;3d" RUN_SERIAL TRUE)
            endif()
            if(ASTRO_PWSH_EXECUTABLE AND ASTRO_GIT_EXECUTABLE
                AND ASTRO_BUILD_CSHARP_RUNTIME AND ASTRO_DOTNET_ROOT
                AND EXISTS "${_astro_metadata_validator_dll}")
                add_test(NAME editor.ai_optimization_pair.integration
                    COMMAND "${ASTRO_PWSH_EXECUTABLE}" -NoProfile -File
                        "${PROJECT_SOURCE_DIR}/scripts/run-optimization-pair.ps1"
                        -BaselineExecutable "$<TARGET_FILE:astro_editor>"
                        -CandidateExecutable "$<TARGET_FILE:astro_editor>"
                        -DotnetRoot "${ASTRO_DOTNET_ROOT}"
                        -ValidatorDll "${_astro_metadata_validator_dll}"
                        -Fixture "${PROJECT_SOURCE_DIR}/tests/fixtures/render3d_scene_project/Assets/Models/triangle.gltf"
                        -OutputDirectory "${PROJECT_BINARY_DIR}/tests/optimization-pair"
                        -VerifyIntegrityFailure)
                set_tests_properties(editor.ai_optimization_pair.integration PROPERTIES
                    TIMEOUT 180 LABELS "integration;ai;optimization;performance;3d" RUN_SERIAL TRUE)
            endif()
        endif()

        add_test(NAME editor.primitive_material.smoke
            COMMAND "${CMAKE_COMMAND}" -DAPP=$<TARGET_FILE:astro_editor>
                -DWORK_DIR=${PROJECT_BINARY_DIR}/tests/editor-primitive-material
                -P "${PROJECT_SOURCE_DIR}/tests/smoke/editor_primitive_material.cmake")
        set_tests_properties(editor.primitive_material.smoke PROPERTIES
            TIMEOUT 60 LABELS "smoke;editor;graphics;render3d;material" RUN_SERIAL TRUE)
        if(TARGET astro_runtime_bgfx_scene3d)
            add_test(NAME editor.runtime_bgfx_game_view.smoke
                COMMAND "${CMAKE_COMMAND}"
                    "-DAPP=$<TARGET_FILE:astro_editor>"
                    "-DWORK_DIR=${PROJECT_BINARY_DIR}/tests/runtime-bgfx-game-view"
                    -P "${PROJECT_SOURCE_DIR}/tests/smoke/editor_runtime_bgfx_game_view.cmake")
            set_tests_properties(editor.runtime_bgfx_game_view.smoke PROPERTIES
                TIMEOUT 60 LABELS "smoke;editor;graphics;render3d;runtime" RUN_SERIAL TRUE)
            add_test(NAME editor.runtime_bgfx_vulkan_game_view.texture.smoke
                COMMAND "${CMAKE_COMMAND}"
                    "-DAPP=$<TARGET_FILE:astro_editor>"
                    "-DWORK_DIR=${PROJECT_BINARY_DIR}/tests/runtime-bgfx-vulkan-game-view"
                    "-DVULKAN=ON"
                    -P "${PROJECT_SOURCE_DIR}/tests/smoke/editor_runtime_bgfx_game_view_texture.cmake")
            set_tests_properties(editor.runtime_bgfx_vulkan_game_view.texture.smoke PROPERTIES
                TIMEOUT 90 LABELS "smoke;editor;graphics;render3d;runtime;vulkan" RUN_SERIAL TRUE
                SKIP_REGULAR_EXPRESSION "VULKAN_BACKEND_UNAVAILABLE;VULKAN_GAME_VIEW_COMPOSITION_UNVERIFIED")
            add_test(NAME editor.runtime_bgfx_vulkan.color_path.chart.smoke
                COMMAND "${CMAKE_COMMAND}"
                    "-DAPP=$<TARGET_FILE:astro_editor>"
                    "-DWORK_DIR=${PROJECT_BINARY_DIR}/tests/runtime-bgfx-vulkan-color-chart"
                    "-DVULKAN=ON"
                    "-DCOLOR_CHART=ON"
                    -P "${PROJECT_SOURCE_DIR}/tests/smoke/editor_runtime_bgfx_game_view_texture.cmake")
            set_tests_properties(editor.runtime_bgfx_vulkan.color_path.chart.smoke PROPERTIES
                TIMEOUT 90 LABELS "smoke;editor;graphics;render3d;runtime;vulkan;color" RUN_SERIAL TRUE
                SKIP_RETURN_CODE 77 SKIP_REGULAR_EXPRESSION "VULKAN_BACKEND_UNAVAILABLE"
                WORKING_DIRECTORY "${PROJECT_BINARY_DIR}")
            add_test(NAME editor.runtime_bgfx_vulkan_game_view.tap.smoke
                COMMAND "${CMAKE_COMMAND}"
                    "-DAPP=$<TARGET_FILE:astro_editor>"
                    "-DWORK_DIR=${PROJECT_BINARY_DIR}/tests/runtime-bgfx-vulkan-game-view-tap"
                    "-DVULKAN=ON"
                    "-DTAP=ON"
                    "-DTAP_SIZE=1100x720"
                    -P "${PROJECT_SOURCE_DIR}/tests/smoke/editor_runtime_bgfx_game_view_texture.cmake")
            set_tests_properties(editor.runtime_bgfx_vulkan_game_view.tap.smoke PROPERTIES
                TIMEOUT 90 LABELS "smoke;editor;graphics;render3d;runtime;vulkan;diagnostics" RUN_SERIAL TRUE
                SKIP_RETURN_CODE 77 SKIP_REGULAR_EXPRESSION "VULKAN_BACKEND_UNAVAILABLE"
                WORKING_DIRECTORY "${PROJECT_BINARY_DIR}")
            add_test(NAME editor.runtime_bgfx_vulkan_game_view.tap.1280x800.smoke
                COMMAND "${CMAKE_COMMAND}"
                    "-DAPP=$<TARGET_FILE:astro_editor>"
                    "-DWORK_DIR=${PROJECT_BINARY_DIR}/tests/runtime-bgfx-vulkan-game-view-tap-1280x800"
                    "-DVULKAN=ON"
                    "-DTAP=ON"
                    "-DTAP_SIZE=1280x800"
                    -P "${PROJECT_SOURCE_DIR}/tests/smoke/editor_runtime_bgfx_game_view_texture.cmake")
            set_tests_properties(editor.runtime_bgfx_vulkan_game_view.tap.1280x800.smoke PROPERTIES
                TIMEOUT 90 LABELS "smoke;editor;graphics;render3d;runtime;vulkan;diagnostics;window" RUN_SERIAL TRUE
                SKIP_RETURN_CODE 77 SKIP_REGULAR_EXPRESSION "VULKAN_BACKEND_UNAVAILABLE"
                WORKING_DIRECTORY "${PROJECT_BINARY_DIR}")
            add_test(NAME editor.runtime_bgfx_vulkan_game_view.tap.resize_stress.smoke
                COMMAND "${CMAKE_COMMAND}"
                    "-DAPP=$<TARGET_FILE:astro_editor>"
                    "-DWORK_DIR=${PROJECT_BINARY_DIR}/tests/runtime-bgfx-vulkan-game-view-tap-resize-stress"
                    "-DVULKAN=ON"
                    "-DTAP=ON"
                    "-DTAP_SIZE=1100x720"
                    "-DSTRESS_CYCLES=2"
                    -P "${PROJECT_SOURCE_DIR}/tests/smoke/editor_runtime_bgfx_game_view_texture.cmake")
            set_tests_properties(editor.runtime_bgfx_vulkan_game_view.tap.resize_stress.smoke PROPERTIES
                TIMEOUT 90 LABELS "smoke;editor;graphics;render3d;runtime;vulkan;diagnostics;resize" RUN_SERIAL TRUE
                SKIP_RETURN_CODE 77 SKIP_REGULAR_EXPRESSION "VULKAN_BACKEND_UNAVAILABLE"
                WORKING_DIRECTORY "${PROJECT_BINARY_DIR}")
          add_test(NAME editor.runtime_bgfx_directional_light.smoke
              COMMAND "${CMAKE_COMMAND}"
                  "-DAPP=$<TARGET_FILE:astro_editor>"
                  "-DWORK_DIR=${PROJECT_BINARY_DIR}/tests/runtime-bgfx-directional-light"
                  -P "${PROJECT_SOURCE_DIR}/tests/smoke/editor_runtime_bgfx_directional_light.cmake")
          set_tests_properties(editor.runtime_bgfx_directional_light.smoke PROPERTIES
              TIMEOUT 60 LABELS "smoke;editor;graphics;render3d;runtime;lighting" RUN_SERIAL TRUE)
          add_test(NAME editor.runtime_bgfx_point_light.smoke
              COMMAND "${CMAKE_COMMAND}"
                  "-DAPP=$<TARGET_FILE:astro_editor>"
                  "-DWORK_DIR=${PROJECT_BINARY_DIR}/tests/runtime-bgfx-point-light"
                  -P "${PROJECT_SOURCE_DIR}/tests/smoke/editor_runtime_bgfx_point_light.cmake")
          set_tests_properties(editor.runtime_bgfx_point_light.smoke PROPERTIES
              TIMEOUT 60 LABELS "smoke;editor;graphics;render3d;runtime;lighting" RUN_SERIAL TRUE)
          add_test(NAME editor.runtime_bgfx_game_view_fallback.smoke
              COMMAND "${CMAKE_COMMAND}"
                  "-DAPP=$<TARGET_FILE:astro_editor>"
                  "-DWORK_DIR=${PROJECT_BINARY_DIR}/tests/runtime-bgfx-game-view-fallback"
                  -P "${PROJECT_SOURCE_DIR}/tests/smoke/editor_runtime_bgfx_game_view_fallback.cmake")
          set_tests_properties(editor.runtime_bgfx_game_view_fallback.smoke PROPERTIES
              TIMEOUT 60 LABELS "smoke;editor;graphics;render3d;runtime;fallback" RUN_SERIAL TRUE)
          add_test(NAME editor.runtime_bgfx_game_view_texture.smoke
              COMMAND "${CMAKE_COMMAND}"
                  "-DAPP=$<TARGET_FILE:astro_editor>"
                  "-DWORK_DIR=${PROJECT_BINARY_DIR}/tests/runtime-bgfx-game-view-texture"
                  -P "${PROJECT_SOURCE_DIR}/tests/smoke/editor_runtime_bgfx_game_view_texture.cmake")
          set_tests_properties(editor.runtime_bgfx_game_view_texture.smoke PROPERTIES
              TIMEOUT 60 LABELS "smoke;editor;graphics;render3d;runtime;texture" RUN_SERIAL TRUE)
          add_test(NAME editor.runtime_bgfx_game_view_mask.smoke
              COMMAND "${CMAKE_COMMAND}"
                  "-DAPP=$<TARGET_FILE:astro_editor>"
                  "-DWORK_DIR=${PROJECT_BINARY_DIR}/tests/runtime-bgfx-game-view-mask"
                  "-DMASK=ON"
                  -P "${PROJECT_SOURCE_DIR}/tests/smoke/editor_runtime_bgfx_game_view_texture.cmake")
          set_tests_properties(editor.runtime_bgfx_game_view_mask.smoke PROPERTIES
              TIMEOUT 60 LABELS "smoke;editor;graphics;render3d;runtime;texture;alpha;mask" RUN_SERIAL TRUE)
          add_test(NAME editor.runtime_bgfx_game_view_mask_vertex_color.smoke
              COMMAND "${CMAKE_COMMAND}"
                  "-DAPP=$<TARGET_FILE:astro_editor>"
                  "-DWORK_DIR=${PROJECT_BINARY_DIR}/tests/runtime-bgfx-game-view-mask-vertex-color"
                  "-DMASK=ON"
                  "-DVERTEX_COLOR_MASK=ON"
                  -P "${PROJECT_SOURCE_DIR}/tests/smoke/editor_runtime_bgfx_game_view_texture.cmake")
          set_tests_properties(editor.runtime_bgfx_game_view_mask_vertex_color.smoke PROPERTIES
              TIMEOUT 60 LABELS "smoke;editor;graphics;render3d;runtime;alpha;mask" RUN_SERIAL TRUE)
          add_test(NAME editor.runtime_bgfx_game_view_mask_lit_color.smoke
              COMMAND "${CMAKE_COMMAND}"
                  "-DAPP=$<TARGET_FILE:astro_editor>"
                  "-DWORK_DIR=${PROJECT_BINARY_DIR}/tests/runtime-bgfx-game-view-mask-lit-color"
                  "-DMASK=ON"
                  "-DLIT_MASK=ON"
                  "-DVERTEX_COLOR_MASK=ON"
                  -P "${PROJECT_SOURCE_DIR}/tests/smoke/editor_runtime_bgfx_game_view_texture.cmake")
          set_tests_properties(editor.runtime_bgfx_game_view_mask_lit_color.smoke PROPERTIES
              TIMEOUT 60 LABELS "smoke;editor;graphics;render3d;runtime;alpha;mask;lighting" RUN_SERIAL TRUE)
          add_test(NAME editor.runtime_bgfx_game_view_mask_lit_textured.smoke
              COMMAND "${CMAKE_COMMAND}"
                  "-DAPP=$<TARGET_FILE:astro_editor>"
                  "-DWORK_DIR=${PROJECT_BINARY_DIR}/tests/runtime-bgfx-game-view-mask-lit-textured"
                  "-DMASK=ON"
                  "-DLIT_MASK=ON"
                  -P "${PROJECT_SOURCE_DIR}/tests/smoke/editor_runtime_bgfx_game_view_texture.cmake")
          set_tests_properties(editor.runtime_bgfx_game_view_mask_lit_textured.smoke PROPERTIES
              TIMEOUT 60 LABELS "smoke;editor;graphics;render3d;runtime;alpha;mask;lighting;texture" RUN_SERIAL TRUE)
          foreach(_mip_filter IN ITEMS 9984 9985 9986 9987)
              add_test(NAME "editor.runtime_bgfx_game_view_mipmap.${_mip_filter}.smoke"
                  COMMAND "${CMAKE_COMMAND}"
                      "-DAPP=$<TARGET_FILE:astro_editor>"
                      "-DWORK_DIR=${PROJECT_BINARY_DIR}/tests/runtime-bgfx-game-view-mipmap-${_mip_filter}"
                      "-DFILTER=${_mip_filter}"
                      -P "${PROJECT_SOURCE_DIR}/tests/smoke/editor_runtime_bgfx_game_view_texture.cmake")
              set_tests_properties("editor.runtime_bgfx_game_view_mipmap.${_mip_filter}.smoke" PROPERTIES
                  TIMEOUT 60 LABELS "smoke;editor;graphics;render3d;runtime;texture;mipmap" RUN_SERIAL TRUE)
          endforeach()
        endif()
    endif()

    add_executable(astro_editor_scene_view_camera_tests
        ../tests/unit/editor/SceneViewCamera3DTests.cpp SceneViewCamera3D.cpp)
    target_link_libraries(astro_editor_scene_view_camera_tests PRIVATE astro_runtime_render3d)
    target_include_directories(astro_editor_scene_view_camera_tests PRIVATE .)
    target_compile_features(astro_editor_scene_view_camera_tests PRIVATE cxx_std_20)
    if(MSVC)
        target_compile_options(astro_editor_scene_view_camera_tests PRIVATE /W4 /permissive- /Zc:__cplusplus /utf-8)
    else()
        target_compile_options(astro_editor_scene_view_camera_tests PRIVATE -Wall -Wextra -Wpedantic)
    endif()
    add_test(NAME editor.scene_view_camera3d.unit COMMAND astro_editor_scene_view_camera_tests)
    set_tests_properties(editor.scene_view_camera3d.unit PROPERTIES LABELS "unit;editor;camera;3d" TIMEOUT 15)

    add_executable(astro_editor_scene_view_render_policy_tests
        ../tests/unit/editor/SceneViewRenderPolicyTests.cpp SceneViewRenderPolicy.cpp)
    target_link_libraries(astro_editor_scene_view_render_policy_tests PRIVATE astro_assets astro_scene)
    target_include_directories(astro_editor_scene_view_render_policy_tests PRIVATE .)
    target_compile_features(astro_editor_scene_view_render_policy_tests PRIVATE cxx_std_20)
    if(MSVC)
        target_compile_options(astro_editor_scene_view_render_policy_tests PRIVATE /W4 /permissive- /Zc:__cplusplus /utf-8)
    else()
        target_compile_options(astro_editor_scene_view_render_policy_tests PRIVATE -Wall -Wextra -Wpedantic)
    endif()
    add_test(NAME editor.scene_view_render_policy.unit COMMAND astro_editor_scene_view_render_policy_tests)
    set_tests_properties(editor.scene_view_render_policy.unit PROPERTIES LABELS "unit;editor;render3d;alpha" TIMEOUT 15)

    add_test(NAME editor.smoke COMMAND astro_editor --smoke)
    set_tests_properties(editor.smoke PROPERTIES TIMEOUT 30 LABELS "smoke;graphics" RUN_SERIAL TRUE)

    add_test(NAME editor.ai_change_review.smoke COMMAND astro_editor --smoke-ai-change-review)
    set_tests_properties(editor.ai_change_review.smoke PROPERTIES
        TIMEOUT 30 LABELS "smoke;editor;ai;commands" RUN_SERIAL TRUE)

    add_test(NAME editor.ai_codex_plan_review.smoke COMMAND astro_editor --smoke-ai-codex-plan-review)
    set_tests_properties(editor.ai_codex_plan_review.smoke PROPERTIES
        TIMEOUT 30 LABELS "smoke;editor;ai;commands;serialization;security" RUN_SERIAL TRUE)

    add_test(NAME editor.ai_csharp_change_review.smoke COMMAND astro_editor --smoke-ai-csharp-change-review)
    set_tests_properties(editor.ai_csharp_change_review.smoke PROPERTIES
        TIMEOUT 30 LABELS "smoke;editor;ai;csharp;filesystem;security" RUN_SERIAL TRUE)

    add_test(NAME editor.ai_native_optimization_proposal_review.smoke
        COMMAND astro_editor --smoke-ai-native-proposal-review)
    set_tests_properties(editor.ai_native_optimization_proposal_review.smoke PROPERTIES
        TIMEOUT 30 LABELS "smoke;editor;ai;optimization;filesystem;security" RUN_SERIAL TRUE)

    if(TARGET astro_ai_game_tester)
        add_test(NAME editor.ai_game_tester.smoke COMMAND astro_editor --smoke-ai-game-tester)
        set_tests_properties(editor.ai_game_tester.smoke PROPERTIES
            TIMEOUT 30 LABELS "smoke;editor;ai;game-test;runtime;input;serialization" RUN_SERIAL TRUE)
        add_test(NAME editor.ai_game_tester.case_visual.smoke
            COMMAND astro_editor --smoke-ai-game-tester-case-visual)
        set_tests_properties(editor.ai_game_tester.case_visual.smoke PROPERTIES
            TIMEOUT 45 LABELS "smoke;editor;ai;game-test;evidence;visual;render3d" RUN_SERIAL TRUE)
        add_test(NAME editor.ai_game_tester.campaign_case_visual.smoke
            COMMAND astro_editor --smoke-ai-game-tester-case-visual-campaign)
        set_tests_properties(editor.ai_game_tester.campaign_case_visual.smoke PROPERTIES
            TIMEOUT 45 LABELS "smoke;editor;ai;game-test;evidence;visual;campaign" RUN_SERIAL TRUE)
        add_test(NAME editor.ai_game_tester.save_case_visual.smoke
            COMMAND astro_editor --smoke-ai-game-tester-case-visual-save)
        set_tests_properties(editor.ai_game_tester.save_case_visual.smoke PROPERTIES
            TIMEOUT 45 LABELS "smoke;editor;ai;game-test;evidence;visual;save" RUN_SERIAL TRUE)
        add_test(NAME editor.ai_game_tester.physics_case_visual.smoke
            COMMAND astro_editor --smoke-ai-game-tester-case-visual-physics)
        set_tests_properties(editor.ai_game_tester.physics_case_visual.smoke PROPERTIES
            TIMEOUT 45 LABELS "smoke;editor;ai;game-test;evidence;visual;physics" RUN_SERIAL TRUE)
        add_test(NAME editor.ai_game_tester.input_case_visual.smoke
            COMMAND astro_editor --smoke-ai-game-tester-case-visual-input)
        set_tests_properties(editor.ai_game_tester.input_case_visual.smoke PROPERTIES
            TIMEOUT 45 LABELS "smoke;editor;ai;game-test;evidence;visual;input" RUN_SERIAL TRUE)
        if(TARGET astro_csharp_script_sample AND TARGET astro_csharp_sandbox_game_test_worker
            AND ASTRO_BUILD_CSHARP_RUNTIME AND ASTRO_DOTNET_ROOT)
            add_test(NAME editor.ai_game_tester.csharp_case_visual.smoke
                COMMAND astro_editor --smoke-ai-game-tester-case-visual-csharp)
            set_tests_properties(editor.ai_game_tester.csharp_case_visual.smoke PROPERTIES
                TIMEOUT 90 LABELS "smoke;editor;ai;game-test;evidence;visual;csharp;security" RUN_SERIAL TRUE)
        endif()
        add_test(NAME editor.ai_game_tester.cancel.smoke COMMAND astro_editor --smoke-ai-game-tester-cancel)
        set_tests_properties(editor.ai_game_tester.cancel.smoke PROPERTIES
            TIMEOUT 30 LABELS "smoke;editor;ai;game-test;cancellation" RUN_SERIAL TRUE)
        add_test(NAME editor.ai_game_tester.evidence.smoke COMMAND astro_editor --smoke-ai-game-tester-evidence)
        set_tests_properties(editor.ai_game_tester.evidence.smoke PROPERTIES
            TIMEOUT 30 LABELS "smoke;editor;ai;game-test;evidence;serialization;security" RUN_SERIAL TRUE)
        add_test(NAME editor.ai_game_tester.game_view_evidence.smoke
            COMMAND astro_editor --smoke-ai-game-tester-game-view-evidence)
        set_tests_properties(editor.ai_game_tester.game_view_evidence.smoke PROPERTIES
            TIMEOUT 30 LABELS "smoke;editor;ai;game-test;evidence;render3d" RUN_SERIAL TRUE)
        add_test(NAME editor.ai_game_tester.game_view_evidence.vulkan.smoke
            COMMAND astro_editor --smoke-ai-game-tester-game-view-evidence-vulkan)
        set_tests_properties(editor.ai_game_tester.game_view_evidence.vulkan.smoke PROPERTIES
            TIMEOUT 45 LABELS "smoke;editor;ai;game-test;evidence;render3d;vulkan" RUN_SERIAL TRUE
            SKIP_RETURN_CODE 77)
    endif()

    add_test(NAME editor.ai_sprite_visibility_review.smoke
        COMMAND astro_editor --smoke-ai-sprite-visibility-review)
    set_tests_properties(editor.ai_sprite_visibility_review.smoke PROPERTIES
        TIMEOUT 30 LABELS "smoke;editor;ai;commands;scene" RUN_SERIAL TRUE)

    add_test(NAME editor.ai_primitive_creation_review.smoke
        COMMAND astro_editor --smoke-ai-primitive-creation-review)
    set_tests_properties(editor.ai_primitive_creation_review.smoke PROPERTIES
        TIMEOUT 30 LABELS "smoke;editor;ai;commands;scene;primitive" RUN_SERIAL TRUE)

    add_test(NAME editor.ai_camera_addition_review.smoke
        COMMAND astro_editor --smoke-ai-camera-addition-review)
    set_tests_properties(editor.ai_camera_addition_review.smoke PROPERTIES
        TIMEOUT 30 LABELS "smoke;editor;ai;commands;scene;camera" RUN_SERIAL TRUE)

    add_test(NAME editor.ai_camera_lens_review.smoke
        COMMAND astro_editor --smoke-ai-camera-lens-review)
    set_tests_properties(editor.ai_camera_lens_review.smoke PROPERTIES
        TIMEOUT 30 LABELS "smoke;editor;ai;commands;scene;camera" RUN_SERIAL TRUE)

    add_test(NAME editor.ai_camera_activation_review.smoke
        COMMAND astro_editor --smoke-ai-camera-activation-review)
    set_tests_properties(editor.ai_camera_activation_review.smoke PROPERTIES
        TIMEOUT 30 LABELS "smoke;editor;ai;commands;scene;camera" RUN_SERIAL TRUE)

    add_test(NAME editor.ai_camera_clear_review.smoke
        COMMAND astro_editor --smoke-ai-camera-clear-review)
    set_tests_properties(editor.ai_camera_clear_review.smoke PROPERTIES
        TIMEOUT 30 LABELS "smoke;editor;ai;commands;scene;camera" RUN_SERIAL TRUE)

    add_test(NAME editor.ai_transform_review.smoke
        COMMAND astro_editor --smoke-ai-transform-review)
    set_tests_properties(editor.ai_transform_review.smoke PROPERTIES
        TIMEOUT 30 LABELS "smoke;editor;ai;commands;scene;camera;transform" RUN_SERIAL TRUE)

    add_test(NAME editor.ai_reparent_review.smoke
        COMMAND astro_editor --smoke-ai-reparent-review)
    set_tests_properties(editor.ai_reparent_review.smoke PROPERTIES
        TIMEOUT 30 LABELS "smoke;editor;ai;commands;scene;camera;hierarchy" RUN_SERIAL TRUE)

    add_test(NAME editor.hierarchy_reparent_drag.smoke
        COMMAND astro_editor --smoke-hierarchy-reparent)
    set_tests_properties(editor.hierarchy_reparent_drag.smoke PROPERTIES
        TIMEOUT 30 LABELS "smoke;editor;commands;scene;hierarchy;input" RUN_SERIAL TRUE)

    add_test(NAME editor.hierarchy_reparent_many_drag.smoke
        COMMAND astro_editor --smoke-hierarchy-reparent-many)
    set_tests_properties(editor.hierarchy_reparent_many_drag.smoke PROPERTIES
        TIMEOUT 30 LABELS "smoke;editor;commands;scene;hierarchy;input" RUN_SERIAL TRUE)

    add_test(NAME editor.hierarchy_multi_transform_inspector.smoke
        COMMAND astro_editor --smoke-hierarchy-multi-transform)
    set_tests_properties(editor.hierarchy_multi_transform_inspector.smoke PROPERTIES
        TIMEOUT 30 LABELS "smoke;editor;commands;scene;hierarchy;inspector;input" RUN_SERIAL TRUE)

    if(TARGET astro_gltf)
        add_test(NAME editor.game_view_camera_no_active.smoke
            COMMAND astro_editor --smoke-game-camera-no-active)
        set_tests_properties(editor.game_view_camera_no_active.smoke PROPERTIES
            TIMEOUT 30 LABELS "smoke;editor;camera;render3d" RUN_SERIAL TRUE)
        add_test(NAME editor.game_view_camera_invalid.smoke
            COMMAND astro_editor --smoke-game-camera-invalid)
        set_tests_properties(editor.game_view_camera_invalid.smoke PROPERTIES
            TIMEOUT 30 LABELS "smoke;editor;camera;render3d" RUN_SERIAL TRUE)
        add_test(NAME editor.game_view_mesh_diagnostic_entity.smoke
            COMMAND astro_editor --smoke-game-diagnostic-entity)
        set_tests_properties(editor.game_view_mesh_diagnostic_entity.smoke PROPERTIES
            TIMEOUT 30 LABELS "smoke;editor;render3d;diagnostics" RUN_SERIAL TRUE)
        add_test(NAME editor.game_view_registered_asset_diagnostic.smoke
            COMMAND astro_editor --smoke-game-diagnostic-asset)
        set_tests_properties(editor.game_view_registered_asset_diagnostic.smoke PROPERTIES
            TIMEOUT 30 LABELS "smoke;editor;render3d;diagnostics;assets" RUN_SERIAL TRUE)
    endif()

    add_test(NAME editor.asset_browser.smoke COMMAND astro_editor --smoke-asset-browser)
    set_tests_properties(editor.asset_browser.smoke PROPERTIES
        TIMEOUT 30 LABELS "smoke;editor;assets;window" RUN_SERIAL TRUE)
    if(TARGET astro_gltf)
        add_test(NAME editor.asset_model_preview.smoke COMMAND astro_editor --smoke-asset-model-preview)
        set_tests_properties(editor.asset_model_preview.smoke PROPERTIES
            TIMEOUT 30 LABELS "smoke;editor;assets;render3d" RUN_SERIAL TRUE)
    endif()

    add_test(NAME editor.window_geometry.sdl.smoke COMMAND astro_editor --smoke-window-geometry)
    set_tests_properties(editor.window_geometry.sdl.smoke PROPERTIES
        TIMEOUT 30 LABELS "smoke;editor;window;SDL3" RUN_SERIAL TRUE)

    add_test(NAME editor.window_mixed_dpi.sdl.smoke COMMAND astro_editor --smoke-window-mixed-dpi)
    set_tests_properties(editor.window_mixed_dpi.sdl.smoke PROPERTIES
        TIMEOUT 30 LABELS "smoke;editor;window;SDL3;dpi" RUN_SERIAL TRUE SKIP_RETURN_CODE 77)

    foreach(_alpha_case IN ITEMS below equal above)
        add_test(NAME editor.scene_view_mask_cutoff.${_alpha_case}.smoke
            COMMAND astro_editor --smoke-mask-${_alpha_case})
        set_tests_properties(editor.scene_view_mask_cutoff.${_alpha_case}.smoke PROPERTIES
            TIMEOUT 30 LABELS "smoke;graphics;render3d;alpha;mask" RUN_SERIAL TRUE)
    endforeach()
    foreach(_lit_case IN ITEMS color textured)
        add_test(NAME editor.scene_view_mask_lit.${_lit_case}.smoke
            COMMAND astro_editor --smoke-mask-lit-${_lit_case})
        set_tests_properties(editor.scene_view_mask_lit.${_lit_case}.smoke PROPERTIES
            TIMEOUT 30 LABELS "smoke;graphics;render3d;alpha;mask;lighting" RUN_SERIAL TRUE)
    endforeach()
    add_test(NAME editor.scene_view_mask_unlit.color.smoke
        COMMAND astro_editor --smoke-mask-unlit-color)
    set_tests_properties(editor.scene_view_mask_unlit.color.smoke PROPERTIES
        TIMEOUT 30 LABELS "smoke;graphics;render3d;alpha;mask" RUN_SERIAL TRUE)
    foreach(_mip_case IN ITEMS near far)
        add_test(NAME editor.scene_view_mask_mips.${_mip_case}.smoke
            COMMAND astro_editor --smoke-mask-mips-${_mip_case})
        set_tests_properties(editor.scene_view_mask_mips.${_mip_case}.smoke PROPERTIES
            TIMEOUT 30 LABELS "smoke;graphics;render3d;alpha;mask;texture" RUN_SERIAL TRUE)
    endforeach()
    foreach(_pattern IN ITEMS checker hole)
        add_test(NAME editor.scene_view_mask_mips.${_pattern}.smoke
            COMMAND astro_editor --smoke-mask-mips-${_pattern})
        set_tests_properties(editor.scene_view_mask_mips.${_pattern}.smoke PROPERTIES
            TIMEOUT 30 LABELS "smoke;graphics;render3d;alpha;mask;texture" RUN_SERIAL TRUE)
    endforeach()
    foreach(_cutoff IN ITEMS 25 75)
        foreach(_partial_case IN ITEMS near far)
            add_test(NAME editor.scene_view_mask_mips.partial.cutoff${_cutoff}.${_partial_case}.smoke
                COMMAND astro_editor --smoke-mask-mips-partial-${_partial_case}-${_cutoff})
            set_tests_properties(editor.scene_view_mask_mips.partial.cutoff${_cutoff}.${_partial_case}.smoke PROPERTIES
                TIMEOUT 30 LABELS "smoke;graphics;render3d;alpha;mask;texture" RUN_SERIAL TRUE)
        endforeach()
    endforeach()
    foreach(_boundary IN ITEMS below first-pass above)
        foreach(_scale IN ITEMS near far)
            add_test(NAME editor.scene_view_mask_mips.boundary.${_boundary}.${_scale}.smoke
                COMMAND astro_editor --smoke-mask-mips-boundary-${_boundary}-${_scale})
            set_tests_properties(editor.scene_view_mask_mips.boundary.${_boundary}.${_scale}.smoke PROPERTIES
                TIMEOUT 30 LABELS "smoke;graphics;render3d;alpha;mask;texture" RUN_SERIAL TRUE)
        endforeach()
    endforeach()
    foreach(_scale IN ITEMS near far)
        add_test(NAME editor.scene_view_mask_mips.mixed_boundary.${_scale}.smoke
            COMMAND astro_editor --smoke-mask-mips-mixed-${_scale})
        set_tests_properties(editor.scene_view_mask_mips.mixed_boundary.${_scale}.smoke PROPERTIES
            TIMEOUT 30 LABELS "smoke;graphics;render3d;alpha;mask;texture" RUN_SERIAL TRUE)
    endforeach()
    foreach(_scale IN ITEMS near far)
        add_test(NAME editor.scene_view_mask_mips.cutoff_transition.${_scale}.smoke
            COMMAND astro_editor --smoke-mask-mips-transition-${_scale})
        set_tests_properties(editor.scene_view_mask_mips.cutoff_transition.${_scale}.smoke PROPERTIES
            TIMEOUT 30 LABELS "smoke;graphics;render3d;alpha;mask;texture" RUN_SERIAL TRUE)
    endforeach()
    foreach(_profile IN ITEMS compact hidpi)
        foreach(_scale IN ITEMS near far)
            add_test(NAME editor.scene_view_mask_mips.cutoff_transition.${_profile}.${_scale}.smoke
                COMMAND astro_editor --smoke-mask-mips-transition-${_profile}-${_scale})
            set_tests_properties(editor.scene_view_mask_mips.cutoff_transition.${_profile}.${_scale}.smoke PROPERTIES
                TIMEOUT 30 LABELS "smoke;graphics;render3d;alpha;mask;texture;window" RUN_SERIAL TRUE)
        endforeach()
    endforeach()
    add_executable(astro_sdl_input_adapter_tests ../tests/unit/runtime/SDLInputAdapterTests.cpp)
    target_link_libraries(astro_sdl_input_adapter_tests PRIVATE astro_runtime_sdl_input)
    target_compile_features(astro_sdl_input_adapter_tests PRIVATE cxx_std_20)
    target_compile_options(astro_sdl_input_adapter_tests PRIVATE /W4 /permissive- /Zc:__cplusplus /utf-8)
    add_test(NAME input.sdl.adapter.smoke COMMAND astro_sdl_input_adapter_tests)
    set_tests_properties(input.sdl.adapter.smoke PROPERTIES TIMEOUT 15 LABELS "smoke;input;SDL3")

    # Keep coordinate-based Editor smoke tests deterministic on high-DPI hosts.
    # The dedicated mixed-DPI smoke must continue using the actual SDL display scale.
    get_property(_astro_editor_tests DIRECTORY PROPERTY TESTS)
    foreach(_astro_test IN LISTS _astro_editor_tests)
        if(_astro_test MATCHES "^editor\\..*" AND NOT _astro_test STREQUAL "editor.window_mixed_dpi.sdl.smoke")
            get_property(_astro_test_labels TEST "${_astro_test}" PROPERTY LABELS)
            if("smoke" IN_LIST _astro_test_labels)
                get_property(_astro_test_environment TEST "${_astro_test}" PROPERTY ENVIRONMENT)
                list(APPEND _astro_test_environment "ASTRO_EDITOR_TEST_UI_SCALE=1")
                set_tests_properties("${_astro_test}" PROPERTIES
                    ENVIRONMENT "${_astro_test_environment}")
            endif()
        endif()
    endforeach()
endif()
