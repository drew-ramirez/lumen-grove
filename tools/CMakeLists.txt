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
