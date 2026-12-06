if(NOT DEFINED APP OR NOT EXISTS "${APP}")
    message(FATAL_ERROR "3D Editor benchmark executable is missing: ${APP}")
endif()

execute_process(
    COMMAND "${APP}" --benchmark-3d
    RESULT_VARIABLE _result
    OUTPUT_VARIABLE _stdout
    ERROR_VARIABLE _stderr
    TIMEOUT 150)

if(NOT _result EQUAL 0)
    message(FATAL_ERROR "3D Editor benchmark failed (${_result})\n${_stdout}\n${_stderr}")
endif()

foreach(_mesh_count IN ITEMS 1 100 500 1000)
    if(NOT _stdout MATCHES "\\[editor-3d-frame-benchmark\\] scene=mesh-grid-${_mesh_count} meshes=${_mesh_count} entities=[0-9]+ scene_target=[0-9]+x[0-9]+ measured_frames=48")
        message(FATAL_ERROR "3D Editor benchmark omitted the ${_mesh_count}-mesh scenario or full frame sample set\n${_stdout}\n${_stderr}")
    endif()
    if(NOT _stdout MATCHES "scene=mesh-grid-${_mesh_count} .*optimization_focus=(mesh-preparation|draw-submission|balanced|measure-more) optimization_evidence=\"[^\"]+\" next_measurement=\"[^\"]+\"")
        message(FATAL_ERROR "3D Editor benchmark omitted a measured optimization focus or its evidence for ${_mesh_count} meshes\n${_stdout}\n${_stderr}")
    endif()
endforeach()

foreach(_phase IN ITEMS mesh_prepare mesh_collect mesh_camera_setup mesh_sort_keys mesh_sort mesh_submit scene3d_cpu app_frame_wall)
    if(NOT _stdout MATCHES "${_phase}_p50_ms=[0-9.]+ ${_phase}_p95_ms=[0-9.]+")
        message(FATAL_ERROR "3D Editor benchmark omitted the ${_phase} preparation/submission/frame timing\n${_stdout}\n${_stderr}")
    endif()
endforeach()

foreach(_phase IN ITEMS mesh_cache_lookup mesh_asset_resolve mesh_geometry_convert mesh_bounds mesh_material_prepare mesh_gpu_upload)
    if(NOT _stdout MATCHES "${_phase}_p50_ms=[0-9.]+ ${_phase}_p95_ms=[0-9.]+")
        message(FATAL_ERROR "3D Editor benchmark omitted the ${_phase} cache/geometry phase\n${_stdout}\n${_stderr}")
    endif()
endforeach()
foreach(_count IN ITEMS mesh_cache_hits mesh_cache_misses mesh_cache_refreshes primitive_cache_hits primitive_cache_misses primitive_cache_refreshes)
    if(NOT _stdout MATCHES "${_count}_p50=[0-9.]+ ${_count}_p95=[0-9.]+")
        message(FATAL_ERROR "3D Editor benchmark omitted the ${_count} warm-cache count\n${_stdout}\n${_stderr}")
    endif()
endforeach()
foreach(_field IN ITEMS cache_lookup_ms asset_resolve_ms geometry_convert_ms bounds_ms material_prepare_ms gpu_upload_ms mesh_cache_hits mesh_cache_misses mesh_cache_refreshes primitive_cache_hits primitive_cache_misses primitive_cache_refreshes)
    if(NOT _stdout MATCHES "first_frame_${_field}=[0-9.]+")
        message(FATAL_ERROR "3D Editor benchmark omitted the first-frame ${_field} cold-path value\n${_stdout}\n${_stderr}")
    endif()
endforeach()
foreach(_field IN ITEMS mesh_model_context_hits mesh_model_context_misses)
    if(NOT _stdout MATCHES "${_field}_p50=[0-9.]+ ${_field}_p95=[0-9.]+")
        message(FATAL_ERROR "3D Editor benchmark omitted the ${_field} frame cache counters\n${_stdout}\n${_stderr}")
    endif()
endforeach()
if(NOT _stdout MATCHES "scene=mesh-grid-1000 .*first_frame_model_context_hits=499 first_frame_model_context_misses=1")
    message(FATAL_ERROR "3D Editor did not reuse one validated model import for the 500-mesh transition misses\n${_stdout}\n${_stderr}")
endif()

if(NOT _stdout MATCHES "mesh_asset_import_ms=[0-9.]+ scene_build_ms=[0-9.]+ process_working_set_mb=([0-9.]+|unavailable) process_private_mb=([0-9.]+|unavailable) editor_executable_bytes=([0-9]+|unavailable) draw_calls_p50=[0-9.]+ mesh_draws_last_frame=1000")
    message(FATAL_ERROR "3D Editor benchmark omitted fixture load, memory, executable size, or final draw-count metrics\n${_stdout}\n${_stderr}")
endif()

message(STATUS "3D Editor full-frame benchmark smoke passed; 4 deterministic mesh counts produced 48 samples each")
