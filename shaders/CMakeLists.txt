set(LUMEN_GROVE_CORE_SHADERS
    shaders/compute/first_image.comp
    shaders/compute/particle_update.comp
    shaders/compute/pathtrace_spheres.comp
    shaders/post/atrous_denoise.comp
    shaders/post/blur.frag
    shaders/post/bright_extract.frag
    shaders/post/fullscreen.vert
    shaders/post/tonemap.frag
    shaders/raster/particle_billboard.frag
    shaders/raster/particle_billboard.vert
    shaders/raster/shadow_depth.vert
    shaders/raster/shadow_mask.vert
    shaders/raster/shadow_mask.frag
    shaders/raster/skybox.frag
    shaders/raster/skybox.vert
    shaders/raster/textured.frag
    shaders/raster/textured.vert
    shaders/raster/triangle.frag
    shaders/raster/triangle.vert
    shaders/raster/validation_depth.vert
    shaders/spacetime/showcase.comp)

set(LUMEN_GROVE_PLAYGROUND_SHADERS
    shaders/compute/boids_update.comp
    shaders/compute/buffer_update.comp
    shaders/compute/cloth_constraints.comp
    shaders/compute/cloth_integrate.comp
    shaders/compute/cluster_build.comp
    shaders/compute/cluster_light_cull.comp
    shaders/compute/field_brush.comp
    shaders/compute/field_update.comp
    shaders/compute/light_cull.comp
    shaders/compute/particle_collision.comp
    shaders/compute/sdf_preview.comp
    shaders/compute/spatial_hash_build.comp
    shaders/compute/spatial_hash_reset.comp
    shaders/compute/terrain_heightmap.comp
    shaders/deferred/gbuffer.frag
    shaders/deferred/gbuffer.vert
    shaders/deferred/lighting.frag
    shaders/post/bilateral_blur.frag
    shaders/post/resolve_reflections.frag
    shaders/post/ssao.frag
    shaders/post/ssr.frag
    shaders/post/taa.frag
    shaders/post/temporal_denoise.comp
    shaders/post/velocity.frag
    shaders/raytracing/basic.rchit
    shaders/raytracing/basic.rgen
    shaders/raytracing/basic.rmiss
    shaders/raytracing/primary.rchit
    shaders/raytracing/primary.rgen
    shaders/raytracing/primary.rmiss
    shaders/raytracing/reflective_primary.rchit
    shaders/raytracing/reflective_primary.rgen
    shaders/raytracing/reflective_primary.rmiss
    shaders/raytracing/reflective_reflection.rmiss
    shaders/raytracing/ray_query_shadow.frag
    shaders/raytracing/shadowed_primary.rchit
    shaders/raytracing/shadowed_primary.rgen
    shaders/raytracing/shadowed_primary.rmiss
    shaders/raytracing/shadowed_shadow.rmiss
    shaders/raster/clustered_pbr.frag
    shaders/raster/clustered_pbr.vert
    shaders/raster/boid_billboard.frag
    shaders/raster/boid_billboard.vert
    shaders/raster/cloth_points.frag
    shaders/raster/cloth_points.vert
    shaders/raster/csm_depth.vert
    shaders/raster/depth_only.vert
    shaders/raster/forward_plus.frag
    shaders/raster/forward_plus.vert
    shaders/raster/mesh.frag
    shaders/raster/mesh.vert
    shaders/raster/terrain_grid.frag
    shaders/raster/terrain_grid.vert
    shaders/raster/transparent_pbr.frag
    shaders/raster/transparent_pbr.vert
    shaders/volumetric/fog_composite.frag
    shaders/volumetric/fog_integrate.frag)

set(LUMEN_GROVE_SHADER_INCLUDES
    shaders/common/bindings.glsl
    shaders/common/csm_sampling.glsl
    shaders/common/gpu_scene.glsl
    shaders/common/lights.glsl
    shaders/common/pathtrace_bsdf.glsl
    shaders/common/pathtrace_lights.glsl
    shaders/common/pathtrace_random.glsl
    shaders/common/pathtrace_sampling.glsl
    shaders/common/pbr.glsl)

list(TRANSFORM LUMEN_GROVE_CORE_SHADERS
     PREPEND "${LUMEN_GROVE_SOURCE_DIR}/")
list(TRANSFORM LUMEN_GROVE_PLAYGROUND_SHADERS
     PREPEND "${LUMEN_GROVE_SOURCE_DIR}/")
list(TRANSFORM LUMEN_GROVE_SHADER_INCLUDES
     PREPEND "${LUMEN_GROVE_SOURCE_DIR}/")

find_program(GLSLC_EXE
    NAMES glslc glslc.exe
    HINTS "$ENV{VULKAN_SDK}/Bin")

set(LUMEN_GROVE_CORE_SPIRV_OUTPUTS)
set(LUMEN_GROVE_PLAYGROUND_SPIRV_OUTPUTS)
foreach(shader IN LISTS LUMEN_GROVE_CORE_SHADERS LUMEN_GROVE_PLAYGROUND_SHADERS)
    file(RELATIVE_PATH shader_rel ${LUMEN_GROVE_SOURCE_DIR}/shaders ${shader})
    set(shader_output ${LUMEN_GROVE_BINARY_DIR}/shaders/${shader_rel}.spv)
    get_filename_component(shader_output_dir ${shader_output} DIRECTORY)

    if(GLSLC_EXE)
        add_custom_command(
            OUTPUT ${shader_output}
            COMMAND ${CMAKE_COMMAND} -E make_directory ${shader_output_dir}
            COMMAND ${GLSLC_EXE} --target-env=vulkan1.3
                    -I ${LUMEN_GROVE_SOURCE_DIR}/shaders ${shader}
                    -o ${shader_output}
            DEPENDS ${shader} ${LUMEN_GROVE_SHADER_INCLUDES}
            COMMENT "Compiling GLSL shader ${shader_rel}"
            VERBATIM)
    else()
        add_custom_command(
            OUTPUT ${shader_output}
            COMMAND ${CMAKE_COMMAND} -E echo
                    "glslc was not found while compiling ${shader_rel}."
            COMMAND ${CMAKE_COMMAND} -E false
            DEPENDS ${shader}
            VERBATIM)
    endif()

    if(shader IN_LIST LUMEN_GROVE_CORE_SHADERS)
        list(APPEND LUMEN_GROVE_CORE_SPIRV_OUTPUTS ${shader_output})
    else()
        list(APPEND LUMEN_GROVE_PLAYGROUND_SPIRV_OUTPUTS ${shader_output})
    endif()
endforeach()

add_custom_target(compile_core_shaders DEPENDS ${LUMEN_GROVE_CORE_SPIRV_OUTPUTS})
add_custom_target(compile_playground_shaders
    DEPENDS ${LUMEN_GROVE_PLAYGROUND_SPIRV_OUTPUTS})
add_custom_target(compile_shaders)
add_dependencies(compile_shaders compile_core_shaders compile_playground_shaders)

set(LUMEN_GROVE_CORE_SPIRV_OUTPUTS
    ${LUMEN_GROVE_CORE_SPIRV_OUTPUTS} PARENT_SCOPE)
set(LUMEN_GROVE_PLAYGROUND_SPIRV_OUTPUTS
    ${LUMEN_GROVE_PLAYGROUND_SPIRV_OUTPUTS} PARENT_SCOPE)

find_program(SPIRV_VAL_EXE
    NAMES spirv-val spirv-val.exe
    HINTS "$ENV{VULKAN_SDK}/Bin")

if(SPIRV_VAL_EXE)
    set(LUMEN_GROVE_SPIRV_VALIDATION_STAMPS)
    foreach(shader_output IN LISTS LUMEN_GROVE_CORE_SPIRV_OUTPUTS
                                   LUMEN_GROVE_PLAYGROUND_SPIRV_OUTPUTS)
        set(validation_stamp "${shader_output}.validated")
        file(RELATIVE_PATH shader_rel "${LUMEN_GROVE_BINARY_DIR}/shaders"
             "${shader_output}")
        add_custom_command(
            OUTPUT "${validation_stamp}"
            COMMAND "${SPIRV_VAL_EXE}" --target-env vulkan1.3 "${shader_output}"
            COMMAND ${CMAKE_COMMAND} -E touch "${validation_stamp}"
            DEPENDS "${shader_output}" "${SPIRV_VAL_EXE}"
            COMMENT "Validating SPIR-V shader ${shader_rel}"
            VERBATIM)
        list(APPEND LUMEN_GROVE_SPIRV_VALIDATION_STAMPS "${validation_stamp}")
    endforeach()

    add_custom_target(validate_spirv
        DEPENDS ${LUMEN_GROVE_SPIRV_VALIDATION_STAMPS})
else()
    add_custom_target(validate_spirv
        COMMAND ${CMAKE_COMMAND} -E echo
                "spirv-val was not found. Install the Vulkan SDK, set VULKAN_SDK or add spirv-val to PATH, and reconfigure CMake."
        COMMAND ${CMAKE_COMMAND} -E false
        VERBATIM)
endif()
