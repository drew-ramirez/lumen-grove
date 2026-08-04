set(LUMEN_GROVE_CPU_RAYTRACE_SOURCES tools/cpu_raytrace.cpp)
list(TRANSFORM LUMEN_GROVE_CPU_RAYTRACE_SOURCES
     PREPEND "${LUMEN_GROVE_SOURCE_DIR}/")

add_executable(cpu_raytrace ${LUMEN_GROVE_CPU_RAYTRACE_SOURCES})
target_link_libraries(cpu_raytrace PRIVATE lumen_grove::core)
lumen_grove_apply_tool_compile_options(cpu_raytrace)
lumen_grove_apply_runtime_output_directory(cpu_raytrace)

lumen_grove_register_format_files(${LUMEN_GROVE_CPU_RAYTRACE_SOURCES})

set(LUMEN_GROVE_BLACKHOLE_CPU_SOURCES tools/blackhole_cpu.cpp)
set(LUMEN_GROVE_BAKE_GEODESIC_LUT_SOURCES tools/bake_geodesic_lut.cpp)
set(LUMEN_GROVE_TOV_PROFILE_SOURCES tools/tov_profile.cpp)
list(TRANSFORM LUMEN_GROVE_BLACKHOLE_CPU_SOURCES
     PREPEND "${LUMEN_GROVE_SOURCE_DIR}/")
list(TRANSFORM LUMEN_GROVE_BAKE_GEODESIC_LUT_SOURCES
     PREPEND "${LUMEN_GROVE_SOURCE_DIR}/")
list(TRANSFORM LUMEN_GROVE_TOV_PROFILE_SOURCES
     PREPEND "${LUMEN_GROVE_SOURCE_DIR}/")

add_executable(blackhole_cpu ${LUMEN_GROVE_BLACKHOLE_CPU_SOURCES})
target_link_libraries(blackhole_cpu PRIVATE lumen_grove::core)
lumen_grove_apply_tool_compile_options(blackhole_cpu)
lumen_grove_apply_runtime_output_directory(blackhole_cpu)

add_executable(bake_geodesic_lut ${LUMEN_GROVE_BAKE_GEODESIC_LUT_SOURCES})
target_link_libraries(bake_geodesic_lut PRIVATE lumen_grove::core)
lumen_grove_apply_tool_compile_options(bake_geodesic_lut)
lumen_grove_apply_runtime_output_directory(bake_geodesic_lut)

add_executable(tov_profile ${LUMEN_GROVE_TOV_PROFILE_SOURCES})
target_link_libraries(tov_profile PRIVATE lumen_grove::core)
lumen_grove_apply_tool_compile_options(tov_profile)
lumen_grove_apply_runtime_output_directory(tov_profile)

lumen_grove_register_format_files(
    ${LUMEN_GROVE_BLACKHOLE_CPU_SOURCES}
    ${LUMEN_GROVE_BAKE_GEODESIC_LUT_SOURCES}
    ${LUMEN_GROVE_TOV_PROFILE_SOURCES})