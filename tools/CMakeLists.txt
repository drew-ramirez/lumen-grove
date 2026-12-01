set(LUMEN_GROVE_VALIDATION_SOURCE
    ${LUMEN_GROVE_SOURCE_DIR}/src/tools/lumen_validation.cpp)
add_executable(lumen_validation ${LUMEN_GROVE_VALIDATION_SOURCE})
target_link_libraries(lumen_validation PRIVATE lumen_grove::core)
lumen_grove_apply_core_compile_options(lumen_validation)
lumen_grove_apply_runtime_output_directory(lumen_validation)
add_dependencies(lumen_validation compile_core_shaders)
lumen_grove_register_format_files(${LUMEN_GROVE_VALIDATION_SOURCE})

if(LUMEN_GROVE_BUILD_PLAYGROUND)
    set(LUMEN_GROVE_PLAYGROUND_TOOL_SOURCES
        ${LUMEN_GROVE_SOURCE_DIR}/tools/cpu_raytrace.cpp
        ${LUMEN_GROVE_SOURCE_DIR}/tools/lumen_playground.cpp)

    add_executable(cpu_raytrace ${LUMEN_GROVE_SOURCE_DIR}/tools/cpu_raytrace.cpp)
    add_executable(lumen_playground
        ${LUMEN_GROVE_SOURCE_DIR}/tools/lumen_playground.cpp)
    add_dependencies(lumen_playground compile_shaders)

    foreach(tool cpu_raytrace lumen_playground)
        target_link_libraries(${tool} PRIVATE lumen_grove::playground)
        lumen_grove_apply_tool_compile_options(${tool})
        lumen_grove_apply_runtime_output_directory(${tool})
    endforeach()

    lumen_grove_register_format_files(${LUMEN_GROVE_PLAYGROUND_TOOL_SOURCES})
endif()

foreach(tool bake_geodesic_lut blackhole_cpu tov_profile)
    set(tool_source "${LUMEN_GROVE_SOURCE_DIR}/tools/${tool}.cpp")
    add_executable(${tool} "${tool_source}")
    target_link_libraries(${tool} PRIVATE lg::spacetime)
    lumen_grove_apply_tool_compile_options(${tool})
    lumen_grove_apply_runtime_output_directory(${tool})
    lumen_grove_register_format_files("${tool_source}")
endforeach()

set(spacetime_lut_dir "${LUMEN_GROVE_BINARY_DIR}/generated/spacetime")
set(spacetime_lut "${spacetime_lut_dir}/showcase_geodesic_lut.txt")
add_custom_command(
    OUTPUT "${spacetime_lut}"
    COMMAND $<TARGET_FILE:bake_geodesic_lut> "${spacetime_lut_dir}/bake" --lut-only
    COMMAND "${CMAKE_COMMAND}" -E rename
            "${spacetime_lut_dir}/bake/showcase_geodesic_lut.txt" "${spacetime_lut}"
    DEPENDS bake_geodesic_lut
    COMMENT "Baking the spacetime geodesic lookup table"
    VERBATIM)
add_custom_target(lumen_grove_spacetime_data DEPENDS "${spacetime_lut}")
add_dependencies(lumen_grove lumen_grove_spacetime_data)
add_dependencies(lumen_validation lumen_grove_spacetime_data)
if(TARGET lumen_playground)
    add_dependencies(lumen_playground lumen_grove_spacetime_data)
endif()
set(LUMEN_GROVE_SPACETIME_LUT "${spacetime_lut}" PARENT_SCOPE)
