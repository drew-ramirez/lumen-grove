set(LUMEN_GROVE_CPU_RAYTRACE_SOURCES tools/cpu_raytrace.cpp)
list(TRANSFORM LUMEN_GROVE_CPU_RAYTRACE_SOURCES
     PREPEND "${LUMEN_GROVE_SOURCE_DIR}/")

add_executable(cpu_raytrace ${LUMEN_GROVE_CPU_RAYTRACE_SOURCES})
target_link_libraries(cpu_raytrace PRIVATE lumen_grove::core)
lumen_grove_apply_tool_compile_options(cpu_raytrace)
lumen_grove_apply_runtime_output_directory(cpu_raytrace)

lumen_grove_register_format_files(${LUMEN_GROVE_CPU_RAYTRACE_SOURCES})
