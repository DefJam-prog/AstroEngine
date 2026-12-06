include_guard(GLOBAL)

function(astro_configure_editor_platform target_name)
    if(NOT TARGET "${target_name}")
        message(FATAL_ERROR "astro_configure_editor_platform requires an existing target: ${target_name}")
    endif()

    if(WIN32 AND MSVC)
        target_compile_options(${target_name} PRIVATE /W4 /EHsc /utf-8 /Zc:__cplusplus /Zc:preprocessor)
        target_link_libraries(${target_name} PRIVATE
            d3d11 dxgi dxguid psapi windowscodecs ole32)
    elseif(CMAKE_SYSTEM_NAME STREQUAL "Linux" AND CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
        target_compile_options(${target_name} PRIVATE -Wall -Wextra -Wpedantic)
    else()
        message(FATAL_ERROR
            "The Editor platform policy supports Windows/MSVC and Linux/GCC-or-Clang configuration only")
    endif()
endfunction()
