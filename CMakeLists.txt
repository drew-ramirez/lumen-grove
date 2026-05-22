cmake_minimum_required(VERSION 3.25)

project(lumen_grove VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

option(LUMEN_GROVE_ENABLE_CLANG_TIDY
       "Run clang-tidy during supported CMake builds." OFF)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

find_package(Vulkan REQUIRED)
find_package(Catch2 CONFIG REQUIRED)
find_package(fastgltf CONFIG REQUIRED)
find_package(glfw3 CONFIG REQUIRED)
find_package(glm CONFIG REQUIRED)
find_package(imgui CONFIG REQUIRED)
find_package(spdlog CONFIG REQUIRED)
find_package(Stb REQUIRED)
find_package(tinyobjloader CONFIG REQUIRED)
find_package(vk-bootstrap CONFIG REQUIRED)
find_package(volk CONFIG REQUIRED)
find_package(VulkanMemoryAllocator CONFIG REQUIRED)

set(LUMEN_GROVE_CORE_SOURCES
    src/app/Application.cpp
    src/app/Input.cpp
    src/app/MaterialViewer.cpp
    src/app/Time.cpp
    src/assets/AssetManager.cpp
    src/assets/AssetPaths.cpp
    src/assets/GltfLoader.cpp
    src/assets/ImageLoader.cpp
    src/assets/ObjLoader.cpp
    src/compute/Boids.cpp
    src/compute/Cloth.cpp
    src/compute/Dispatch.cpp
    src/compute/Field.cpp
    src/compute/ComputePipeline.cpp
    src/compute/ComputeImage.cpp
    src/compute/BufferUpdate.cpp
    src/compute/ParticleSim.cpp
    src/compute/QueuePolicy.cpp
    src/compute/Sdf.cpp
    src/compute/SpatialHash.cpp
    src/compute/StorageBuffer.cpp
    src/compute/Terrain.cpp
    src/compute/SimulationControls.cpp
    src/compute/GpuCulling.cpp
    src/core/Logger.cpp
    src/passes/CascadedShadowPass.cpp
    src/passes/BloomPass.cpp
    src/passes/ComputeImagePass.cpp
    src/passes/DenoisePass.cpp
    src/passes/ClearPass.cpp
    src/passes/ClusteredLightingPass.cpp
    src/passes/DeferredLightingPass.cpp
    src/passes/DepthPrepass.cpp
    src/passes/ForwardPlusPass.cpp
    src/passes/GBufferPass.cpp
    src/passes/MeshPass.cpp
    src/passes/ParticlePass.cpp
    src/passes/ShadowPass.cpp
    src/passes/SkyboxPass.cpp
    src/passes/SsaoPass.cpp
    src/passes/SsrPass.cpp
    src/passes/TaaPass.cpp
    src/passes/ToneMapPass.cpp
    src/passes/TransparentPass.cpp
    src/passes/TrianglePass.cpp
    src/passes/VelocityPass.cpp
    src/passes/VolumetricFogPass.cpp
    src/platform/Window.cpp
    src/raytracing_cpu/AnalyticGeometry.cpp
    src/raytracing_cpu/Bvh.cpp
    src/raytracing_cpu/CpuRayTracer.cpp
    src/raytracing_cpu/CpuMeshTracer.cpp
    src/raytracing_cpu/Ray.cpp
    src/raytracing_cpu/Triangle.cpp
    src/raytracing/AccelerationStructure.cpp
    src/raytracing/BlasBuilder.cpp
    src/raytracing/RaygenDebugImage.cpp
    src/raytracing/RayTracePrimary.cpp
    src/raytracing/RayTraceReflections.cpp
    src/raytracing/RayTraceShadows.cpp
    src/raytracing/RayQueryGate.cpp
    src/raytracing/HybridRayQueryDebug.cpp
    src/raytracing/GltfRtScene.cpp
    src/raytracing/GltfRtPreview.cpp
    src/raytracing/PathTracer.cpp
    src/raytracing/RayTracingPipeline.cpp
    src/raytracing/RayTracingCapabilities.cpp
    src/raytracing/RayTracingContext.cpp
    src/raytracing/RayTracingStatus.cpp
    src/raytracing/ShaderBindingTable.cpp
    src/raytracing/TlasBuilder.cpp
    src/render/AdvancedRasterPipeline.cpp
    src/render/Batcher.cpp
    src/render/Bounds.cpp
    src/render/Camera.cpp
    src/render/Culling.cpp
    src/render/GpuScene.cpp
    src/render/ImGuiLayer.cpp
    src/render/LightGizmos.cpp
    src/render/Lighting.cpp
    src/render/Mesh.cpp
    src/render/Particle.cpp
    src/render/Renderer.cpp
    src/render/RenderGraph.cpp
    src/render/RenderState.cpp
    src/render/ShadowConfig.cpp
    src/render/TangentBuilder.cpp
    src/render/Texture.cpp
    src/render/Transparency.cpp
    src/scene/Scene.cpp
    src/scene/SceneSerializer.cpp
    src/scene/Transform.cpp
    src/tools/GpuProfiler.cpp
    src/vk/Buffer.cpp
    src/vk/Commands.cpp
    src/vk/DebugUtils.cpp
    src/vk/Descriptor.cpp
    src/vk/DescriptorIndexing.cpp
    src/vk/Device.cpp
    src/vk/Image.cpp
    src/vk/Memory.cpp
    src/vk/Pipeline.cpp
    src/vk/PipelineCache.cpp
    src/vk/ShaderInterface.cpp
    src/vk/ShaderModule.cpp
    src/vk/Swapchain.cpp
    src/vk/Sync.cpp
    src/vk/Volk.cpp
    src/vk/VulkanContext.cpp)

set(LUMEN_GROVE_CORE_HEADERS
    src/app/Application.hpp
    src/app/Input.hpp
    src/app/MaterialViewer.hpp
    src/app/Time.hpp
    src/assets/AssetManager.hpp
    src/assets/AssetPaths.hpp
    src/assets/GltfLoader.hpp
    src/assets/ImageLoader.hpp
    src/assets/ObjLoader.hpp
    src/compute/Boids.hpp
    src/compute/Cloth.hpp
    src/compute/Dispatch.hpp
    src/compute/Field.hpp
    src/compute/ComputePipeline.hpp
    src/compute/ComputeImage.hpp
    src/compute/BufferUpdate.hpp
    src/compute/ParticleSim.hpp
    src/compute/QueuePolicy.hpp
    src/compute/Sdf.hpp
    src/compute/SpatialHash.hpp
    src/compute/StorageBuffer.hpp
    src/compute/Terrain.hpp
    src/compute/SimulationControls.hpp
    src/compute/GpuCulling.hpp
    src/core/Logger.hpp
    src/core/Math.hpp
    src/passes/CascadedShadowPass.hpp
    src/passes/BloomPass.hpp
    src/passes/ComputeImagePass.hpp
    src/passes/DenoisePass.hpp
    src/passes/ClearPass.hpp
    src/passes/ClusteredLightingPass.hpp
    src/passes/DeferredLightingPass.hpp
    src/passes/DepthPrepass.hpp
    src/passes/ForwardPlusPass.hpp
    src/passes/GBufferPass.hpp
    src/passes/MeshPass.hpp
    src/passes/ParticlePass.hpp
    src/passes/ShadowPass.hpp
    src/passes/SkyboxPass.hpp
    src/passes/SsaoPass.hpp
    src/passes/SsrPass.hpp
    src/passes/TaaPass.hpp
    src/passes/ToneMapPass.hpp
    src/passes/TransparentPass.hpp
    src/passes/TrianglePass.hpp
    src/passes/VelocityPass.hpp
    src/passes/VolumetricFogPass.hpp
    src/platform/Window.hpp
    src/raytracing_cpu/AnalyticGeometry.hpp
    src/raytracing_cpu/Bvh.hpp
    src/raytracing_cpu/CpuRayTracer.hpp
    src/raytracing_cpu/CpuMeshTracer.hpp
    src/raytracing_cpu/Ray.hpp
    src/raytracing_cpu/Triangle.hpp
    src/raytracing/AccelerationStructure.hpp
    src/raytracing/BlasBuilder.hpp
    src/raytracing/RaygenDebugImage.hpp
    src/raytracing/RayTracePrimary.hpp
    src/raytracing/RayTraceReflections.hpp
    src/raytracing/RayTraceShadows.hpp
    src/raytracing/RayQueryGate.hpp
    src/raytracing/HybridRayQueryDebug.hpp
    src/raytracing/GltfRtScene.hpp
    src/raytracing/GltfRtPreview.hpp
    src/raytracing/PathTracer.hpp
    src/raytracing/RayTracingPipeline.hpp
    src/raytracing/RayTracingCapabilities.hpp
    src/raytracing/RayTracingContext.hpp
    src/raytracing/RayTracingStatus.hpp
    src/raytracing/ShaderBindingTable.hpp
    src/raytracing/TlasBuilder.hpp
    src/render/AdvancedRasterPipeline.hpp
    src/render/Batcher.hpp
    src/render/Bounds.hpp
    src/render/Camera.hpp
    src/render/Culling.hpp
    src/render/DescriptorModel.hpp
    src/render/DrawPacket.hpp
    src/render/GpuScene.hpp
    src/render/Handle.hpp
    src/render/ImGuiLayer.hpp
    src/render/LightGizmos.hpp
    src/render/Lighting.hpp
    src/render/Materials.hpp
    src/render/Mesh.hpp
    src/render/Particle.hpp
    src/render/RenderFeatures.hpp
    src/render/RenderTargets.hpp
    src/render/Renderer.hpp
    src/render/RendererStats.hpp
    src/render/RenderGraph.hpp
    src/render/RenderState.hpp
    src/render/ShadowConfig.hpp
    src/render/TangentBuilder.hpp
    src/render/Texture.hpp
    src/render/Transparency.hpp
    src/scene/Scene.hpp
    src/scene/Components.hpp
    src/scene/SceneSerializer.hpp
    src/scene/Transform.hpp
    src/tools/GpuProfiler.hpp
    src/vk/Buffer.hpp
    src/vk/Commands.hpp
    src/vk/DebugUtils.hpp
    src/vk/DeletionQueue.hpp
    src/vk/Descriptor.hpp
    src/vk/DescriptorIndexing.hpp
    src/vk/Device.hpp
    src/vk/FrameContext.hpp
    src/vk/Image.hpp
    src/vk/Memory.hpp
    src/vk/Pipeline.hpp
    src/vk/PipelineCache.hpp
    src/vk/ShaderInterface.hpp
    src/vk/ShaderModule.hpp
    src/vk/Swapchain.hpp
    src/vk/Sync.hpp
    src/vk/VulkanContext.hpp)

add_library(lumen_grove_core STATIC
    ${LUMEN_GROVE_CORE_SOURCES}
    ${LUMEN_GROVE_CORE_HEADERS})
add_library(lumen_grove::core ALIAS lumen_grove_core)

target_include_directories(lumen_grove_core
    PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}/src
    PRIVATE
        ${Stb_INCLUDE_DIR})

target_compile_definitions(lumen_grove_core
    PUBLIC
        GLFW_INCLUDE_NONE
        LG_ASSET_DIR=\"${CMAKE_SOURCE_DIR}/assets\"
        GLM_FORCE_DEPTH_ZERO_TO_ONE
        GLM_FORCE_RADIANS
        LG_SOURCE_DIR=\"${CMAKE_SOURCE_DIR}\"
        LG_SHADER_DIR=\"${CMAKE_BINARY_DIR}/shaders\"
        VOLK_NAMESPACE
        VK_NO_PROTOTYPES
        VMA_DYNAMIC_VULKAN_FUNCTIONS=1
        VMA_STATIC_VULKAN_FUNCTIONS=0)

target_link_libraries(lumen_grove_core
    PUBLIC
        glfw
        fastgltf::fastgltf
        glm::glm
        imgui::imgui
        spdlog::spdlog
        tinyobjloader::tinyobjloader
        vk-bootstrap::vk-bootstrap
        volk::volk_headers
        GPUOpen::VulkanMemoryAllocator
        Vulkan::Vulkan)

if(MSVC)
    target_compile_options(lumen_grove_core PRIVATE /W4 /permissive- /EHsc)
else()
    target_compile_options(lumen_grove_core PRIVATE -Wall -Wextra -Wpedantic)
endif()

add_executable(lumen_grove src/main.cpp)
target_link_libraries(lumen_grove PRIVATE lumen_grove::core)

add_executable(lumen_grove_shader_validator src/tools/validate_shaders.cpp)
target_link_libraries(lumen_grove_shader_validator PRIVATE lumen_grove::core)
add_executable(cpu_raytrace tools/cpu_raytrace.cpp)
target_link_libraries(cpu_raytrace PRIVATE lumen_grove::core)
if(MSVC)
    target_compile_options(lumen_grove PRIVATE /EHsc)
    target_compile_options(lumen_grove_shader_validator PRIVATE /EHsc)
    target_compile_options(cpu_raytrace PRIVATE /EHsc)
endif()

set(LUMEN_GROVE_SHADERS
    ${CMAKE_SOURCE_DIR}/shaders/compute/boids_update.comp
    ${CMAKE_SOURCE_DIR}/shaders/compute/buffer_update.comp
    ${CMAKE_SOURCE_DIR}/shaders/compute/cloth_constraints.comp
    ${CMAKE_SOURCE_DIR}/shaders/compute/cloth_integrate.comp
    ${CMAKE_SOURCE_DIR}/shaders/compute/cluster_build.comp
    ${CMAKE_SOURCE_DIR}/shaders/compute/cluster_light_cull.comp
    ${CMAKE_SOURCE_DIR}/shaders/compute/field_brush.comp
    ${CMAKE_SOURCE_DIR}/shaders/compute/field_update.comp
    ${CMAKE_SOURCE_DIR}/shaders/compute/first_image.comp
    ${CMAKE_SOURCE_DIR}/shaders/compute/light_cull.comp
    ${CMAKE_SOURCE_DIR}/shaders/compute/particle_collision.comp
    ${CMAKE_SOURCE_DIR}/shaders/compute/particle_update.comp
    ${CMAKE_SOURCE_DIR}/shaders/compute/pathtrace_spheres.comp
    ${CMAKE_SOURCE_DIR}/shaders/compute/sdf_preview.comp
    ${CMAKE_SOURCE_DIR}/shaders/compute/spatial_hash_build.comp
    ${CMAKE_SOURCE_DIR}/shaders/compute/spatial_hash_reset.comp
    ${CMAKE_SOURCE_DIR}/shaders/compute/terrain_heightmap.comp
    ${CMAKE_SOURCE_DIR}/shaders/deferred/gbuffer.frag
    ${CMAKE_SOURCE_DIR}/shaders/deferred/gbuffer.vert
    ${CMAKE_SOURCE_DIR}/shaders/deferred/lighting.frag
    ${CMAKE_SOURCE_DIR}/shaders/post/atrous_denoise.comp
    ${CMAKE_SOURCE_DIR}/shaders/post/bilateral_blur.frag
    ${CMAKE_SOURCE_DIR}/shaders/post/blur.frag
    ${CMAKE_SOURCE_DIR}/shaders/post/bright_extract.frag
    ${CMAKE_SOURCE_DIR}/shaders/post/fullscreen.vert
    ${CMAKE_SOURCE_DIR}/shaders/post/resolve_reflections.frag
    ${CMAKE_SOURCE_DIR}/shaders/post/ssao.frag
    ${CMAKE_SOURCE_DIR}/shaders/post/ssr.frag
    ${CMAKE_SOURCE_DIR}/shaders/post/taa.frag
    ${CMAKE_SOURCE_DIR}/shaders/post/temporal_denoise.comp
    ${CMAKE_SOURCE_DIR}/shaders/post/tonemap.frag
    ${CMAKE_SOURCE_DIR}/shaders/post/velocity.frag
    ${CMAKE_SOURCE_DIR}/shaders/raytracing/basic.rchit
    ${CMAKE_SOURCE_DIR}/shaders/raytracing/basic.rgen
    ${CMAKE_SOURCE_DIR}/shaders/raytracing/basic.rmiss
    ${CMAKE_SOURCE_DIR}/shaders/raytracing/primary.rchit
    ${CMAKE_SOURCE_DIR}/shaders/raytracing/primary.rgen
    ${CMAKE_SOURCE_DIR}/shaders/raytracing/primary.rmiss
    ${CMAKE_SOURCE_DIR}/shaders/raytracing/reflective_primary.rchit
    ${CMAKE_SOURCE_DIR}/shaders/raytracing/reflective_primary.rgen
    ${CMAKE_SOURCE_DIR}/shaders/raytracing/reflective_primary.rmiss
    ${CMAKE_SOURCE_DIR}/shaders/raytracing/reflective_reflection.rmiss
    ${CMAKE_SOURCE_DIR}/shaders/raytracing/ray_query_shadow.frag
    ${CMAKE_SOURCE_DIR}/shaders/raytracing/shadowed_primary.rchit
    ${CMAKE_SOURCE_DIR}/shaders/raytracing/shadowed_primary.rgen
    ${CMAKE_SOURCE_DIR}/shaders/raytracing/shadowed_primary.rmiss
    ${CMAKE_SOURCE_DIR}/shaders/raytracing/shadowed_shadow.rmiss
    ${CMAKE_SOURCE_DIR}/shaders/raster/clustered_pbr.frag
    ${CMAKE_SOURCE_DIR}/shaders/raster/clustered_pbr.vert
    ${CMAKE_SOURCE_DIR}/shaders/raster/boid_billboard.frag
    ${CMAKE_SOURCE_DIR}/shaders/raster/boid_billboard.vert
    ${CMAKE_SOURCE_DIR}/shaders/raster/cloth_points.frag
    ${CMAKE_SOURCE_DIR}/shaders/raster/cloth_points.vert
    ${CMAKE_SOURCE_DIR}/shaders/raster/csm_depth.vert
    ${CMAKE_SOURCE_DIR}/shaders/raster/depth_only.vert
    ${CMAKE_SOURCE_DIR}/shaders/raster/forward_plus.frag
    ${CMAKE_SOURCE_DIR}/shaders/raster/forward_plus.vert
    ${CMAKE_SOURCE_DIR}/shaders/raster/mesh.frag
    ${CMAKE_SOURCE_DIR}/shaders/raster/mesh.vert
    ${CMAKE_SOURCE_DIR}/shaders/raster/particle_billboard.frag
    ${CMAKE_SOURCE_DIR}/shaders/raster/particle_billboard.vert
    ${CMAKE_SOURCE_DIR}/shaders/raster/shadow_depth.vert
    ${CMAKE_SOURCE_DIR}/shaders/raster/skybox.frag
    ${CMAKE_SOURCE_DIR}/shaders/raster/skybox.vert
    ${CMAKE_SOURCE_DIR}/shaders/raster/terrain_grid.frag
    ${CMAKE_SOURCE_DIR}/shaders/raster/terrain_grid.vert
    ${CMAKE_SOURCE_DIR}/shaders/raster/textured.frag
    ${CMAKE_SOURCE_DIR}/shaders/raster/textured.vert
    ${CMAKE_SOURCE_DIR}/shaders/raster/transparent_pbr.frag
    ${CMAKE_SOURCE_DIR}/shaders/raster/transparent_pbr.vert
    ${CMAKE_SOURCE_DIR}/shaders/raster/triangle.frag
    ${CMAKE_SOURCE_DIR}/shaders/raster/triangle.vert
    ${CMAKE_SOURCE_DIR}/shaders/volumetric/fog_composite.frag
    ${CMAKE_SOURCE_DIR}/shaders/volumetric/fog_integrate.frag)

set(LUMEN_GROVE_SHADER_INCLUDES
    ${CMAKE_SOURCE_DIR}/shaders/common/bindings.glsl
    ${CMAKE_SOURCE_DIR}/shaders/common/csm_sampling.glsl
    ${CMAKE_SOURCE_DIR}/shaders/common/gpu_scene.glsl
    ${CMAKE_SOURCE_DIR}/shaders/common/lights.glsl
    ${CMAKE_SOURCE_DIR}/shaders/common/pathtrace_bsdf.glsl
    ${CMAKE_SOURCE_DIR}/shaders/common/pathtrace_lights.glsl
    ${CMAKE_SOURCE_DIR}/shaders/common/pathtrace_random.glsl
    ${CMAKE_SOURCE_DIR}/shaders/common/pathtrace_sampling.glsl
    ${CMAKE_SOURCE_DIR}/shaders/common/pbr.glsl)

find_program(GLSLC_EXE
    NAMES glslc glslc.exe
    HINTS "$ENV{VULKAN_SDK}/Bin")

set(LUMEN_GROVE_SPIRV_OUTPUTS)
foreach(shader ${LUMEN_GROVE_SHADERS})
    file(RELATIVE_PATH shader_rel ${CMAKE_SOURCE_DIR}/shaders ${shader})
    set(shader_output ${CMAKE_BINARY_DIR}/shaders/${shader_rel}.spv)
    get_filename_component(shader_output_dir ${shader_output} DIRECTORY)

    if(GLSLC_EXE)
        add_custom_command(
            OUTPUT ${shader_output}
            COMMAND ${CMAKE_COMMAND} -E make_directory ${shader_output_dir}
            COMMAND ${GLSLC_EXE} --target-env=vulkan1.3
                    -I ${CMAKE_SOURCE_DIR}/shaders ${shader}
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

    list(APPEND LUMEN_GROVE_SPIRV_OUTPUTS ${shader_output})
endforeach()

add_custom_target(compile_shaders DEPENDS ${LUMEN_GROVE_SPIRV_OUTPUTS})
add_dependencies(lumen_grove compile_shaders)

add_executable(lumen_grove_tests
    tests/app/ApplicationTests.cpp
    tests/app/InputTests.cpp
    tests/app/MaterialViewerTests.cpp
    tests/app/TimeTests.cpp
    tests/assets/AssetManagerTests.cpp
    tests/assets/GltfLoaderTests.cpp
    tests/assets/ImageLoaderTests.cpp
    tests/assets/ObjLoaderTests.cpp
    tests/compute/BoidsTests.cpp
    tests/compute/ClothTests.cpp
    tests/compute/DispatchTests.cpp
    tests/compute/FieldTests.cpp
    tests/compute/ComputeImageTests.cpp
    tests/compute/BufferUpdateTests.cpp
    tests/compute/ParticleSimTests.cpp
    tests/compute/QueuePolicyTests.cpp
    tests/compute/SdfTests.cpp
    tests/compute/SpatialHashTests.cpp
    tests/compute/StorageBufferTests.cpp
    tests/compute/TerrainTests.cpp
    tests/compute/SimulationControlsTests.cpp
    tests/math/CameraTests.cpp
    tests/raytracing_cpu/BvhTests.cpp
    tests/raytracing_cpu/CpuMeshTracerTests.cpp
    tests/raytracing_cpu/CpuRayTracerTests.cpp
    tests/raytracing_cpu/RayPrimitivesTests.cpp
    tests/raytracing_cpu/TriangleAabbTests.cpp
    tests/raytracing/AccelerationStructureTests.cpp
    tests/raytracing/BlasBuilderTests.cpp
    tests/raytracing/RaygenDebugImageTests.cpp
    tests/raytracing/GltfRtSceneTests.cpp
    tests/raytracing/GltfRtPreviewTests.cpp
    tests/raytracing/HybridRayQueryDebugTests.cpp
    tests/raytracing/PathTracerTests.cpp
    tests/raytracing/RayQueryGateTests.cpp
    tests/raytracing/RayTracePrimaryTests.cpp
    tests/raytracing/RayTraceReflectionsTests.cpp
    tests/raytracing/RayTraceShadowsTests.cpp
    tests/raytracing/RayTracingCapabilitiesTests.cpp
    tests/raytracing/RayTracingContextTests.cpp
    tests/raytracing/RayTracingPipelineTests.cpp
    tests/raytracing/RayTracingStatusTests.cpp
    tests/raytracing/ShaderBindingTableTests.cpp
    tests/raytracing/TlasBuilderTests.cpp
    tests/render/BatcherTests.cpp
    tests/render/AdvancedRasterPipelineTests.cpp
    tests/render/CullingTests.cpp
    tests/render/DenoisePassTests.cpp
    tests/render/GpuDrivenFeatureTests.cpp
    tests/render/GpuProfilerTests.cpp
    tests/render/DescriptorModelTests.cpp
    tests/render/GpuSceneTests.cpp
    tests/render/LightGizmoTests.cpp
    tests/render/LightingTests.cpp
    tests/render/MaterialTests.cpp
    tests/render/MeshTests.cpp
    tests/render/PipelineCacheTests.cpp
    tests/render/RenderGraphTests.cpp
    tests/render/RenderFeatureSettingsTests.cpp
    tests/render/RenderTargetsTests.cpp
    tests/render/ShadowConfigTests.cpp
    tests/render/TangentBuilderTests.cpp
    tests/render/TextureTests.cpp
    tests/scene/SceneTests.cpp
    tests/smoke/basic_renderer_smoke.cpp
    tests/smoke/renderer_arch_smoke.cpp
    tests/smoke/windowed_renderer_smoke.cpp
    tests/vk/DeletionQueueTests.cpp
    tests/vk/ShaderInterfaceTests.cpp)
target_link_libraries(lumen_grove_tests
    PRIVATE
        Catch2::Catch2WithMain
        lumen_grove::core)
if(MSVC)
    target_compile_options(lumen_grove_tests PRIVATE /EHsc)
endif()
add_dependencies(lumen_grove_tests compile_shaders)

include(CTest)
include(Catch)
catch_discover_tests(lumen_grove_tests)

add_test(NAME lumen_grove_smoke COMMAND lumen_grove --smoke)
add_test(NAME shader_interface_manifest COMMAND lumen_grove_shader_validator)

set(LUMEN_GROVE_FORMAT_FILES
    ${LUMEN_GROVE_CORE_SOURCES}
    ${LUMEN_GROVE_CORE_HEADERS}
    src/main.cpp
    src/tools/validate_shaders.cpp
    tools/cpu_raytrace.cpp
    tests/app/ApplicationTests.cpp
    tests/app/InputTests.cpp
    tests/app/MaterialViewerTests.cpp
    tests/app/TimeTests.cpp
    tests/assets/AssetManagerTests.cpp
    tests/assets/GltfLoaderTests.cpp
    tests/assets/ImageLoaderTests.cpp
    tests/assets/ObjLoaderTests.cpp
    tests/compute/BoidsTests.cpp
    tests/compute/ClothTests.cpp
    tests/compute/DispatchTests.cpp
    tests/compute/FieldTests.cpp
    tests/compute/ComputeImageTests.cpp
    tests/compute/BufferUpdateTests.cpp
    tests/compute/ParticleSimTests.cpp
    tests/compute/QueuePolicyTests.cpp
    tests/compute/SdfTests.cpp
    tests/compute/SpatialHashTests.cpp
    tests/compute/StorageBufferTests.cpp
    tests/compute/TerrainTests.cpp
    tests/compute/SimulationControlsTests.cpp
    tests/math/CameraTests.cpp
    tests/raytracing_cpu/BvhTests.cpp
    tests/raytracing_cpu/CpuMeshTracerTests.cpp
    tests/raytracing_cpu/CpuRayTracerTests.cpp
    tests/raytracing_cpu/RayPrimitivesTests.cpp
    tests/raytracing_cpu/TriangleAabbTests.cpp
    tests/raytracing/AccelerationStructureTests.cpp
    tests/raytracing/BlasBuilderTests.cpp
    tests/raytracing/RaygenDebugImageTests.cpp
    tests/raytracing/GltfRtSceneTests.cpp
    tests/raytracing/GltfRtPreviewTests.cpp
    tests/raytracing/HybridRayQueryDebugTests.cpp
    tests/raytracing/PathTracerTests.cpp
    tests/raytracing/RayQueryGateTests.cpp
    tests/raytracing/RayTracePrimaryTests.cpp
    tests/raytracing/RayTraceReflectionsTests.cpp
    tests/raytracing/RayTraceShadowsTests.cpp
    tests/raytracing/RayTracingCapabilitiesTests.cpp
    tests/raytracing/RayTracingContextTests.cpp
    tests/raytracing/RayTracingPipelineTests.cpp
    tests/raytracing/RayTracingStatusTests.cpp
    tests/raytracing/ShaderBindingTableTests.cpp
    tests/raytracing/TlasBuilderTests.cpp
    tests/render/BatcherTests.cpp
    tests/render/AdvancedRasterPipelineTests.cpp
    tests/render/CullingTests.cpp
    tests/render/DenoisePassTests.cpp
    tests/render/GpuDrivenFeatureTests.cpp
    tests/render/GpuProfilerTests.cpp
    tests/render/DescriptorModelTests.cpp
    tests/render/GpuSceneTests.cpp
    tests/render/LightGizmoTests.cpp
    tests/render/LightingTests.cpp
    tests/render/MaterialTests.cpp
    tests/render/MeshTests.cpp
    tests/render/PipelineCacheTests.cpp
    tests/render/RenderGraphTests.cpp
    tests/render/RenderFeatureSettingsTests.cpp
    tests/render/RenderTargetsTests.cpp
    tests/render/ShadowConfigTests.cpp
    tests/render/TangentBuilderTests.cpp
    tests/render/TextureTests.cpp
    tests/scene/SceneTests.cpp
    tests/smoke/basic_renderer_smoke.cpp
    tests/smoke/renderer_arch_smoke.cpp
    tests/smoke/windowed_renderer_smoke.cpp
    tests/vk/DeletionQueueTests.cpp
    tests/vk/ShaderInterfaceTests.cpp)

if(WIN32)
    list(APPEND LUMEN_GROVE_LLVM_HINTS
        "C:/Program Files/LLVM/bin"
        "C:/Program Files (x86)/Microsoft Visual Studio/2022/BuildTools/VC/Tools/Llvm/x64/bin"
        "C:/Program Files (x86)/Microsoft Visual Studio/2022/BuildTools/VC/Tools/Llvm/bin"
        "C:/Program Files/Microsoft Visual Studio/2022/Community/VC/Tools/Llvm/x64/bin"
        "C:/Program Files/Microsoft Visual Studio/2022/Community/VC/Tools/Llvm/bin"
        "C:/Program Files/Microsoft Visual Studio/2022/Professional/VC/Tools/Llvm/x64/bin"
        "C:/Program Files/Microsoft Visual Studio/2022/Professional/VC/Tools/Llvm/bin"
        "C:/Program Files/Microsoft Visual Studio/2022/Enterprise/VC/Tools/Llvm/x64/bin"
        "C:/Program Files/Microsoft Visual Studio/2022/Enterprise/VC/Tools/Llvm/bin")
endif()

find_program(CLANG_FORMAT_EXE NAMES clang-format clang-format.exe
             HINTS ${LUMEN_GROVE_LLVM_HINTS})

if(CLANG_FORMAT_EXE AND LUMEN_GROVE_FORMAT_FILES)
    add_custom_target(format-check
        COMMAND ${CLANG_FORMAT_EXE} --dry-run --Werror --style=file
                ${LUMEN_GROVE_FORMAT_FILES}
        WORKING_DIRECTORY ${CMAKE_SOURCE_DIR}
        COMMENT "Checking clang-format")

    add_custom_target(format
        COMMAND ${CLANG_FORMAT_EXE} -i --style=file
                ${LUMEN_GROVE_FORMAT_FILES}
        WORKING_DIRECTORY ${CMAKE_SOURCE_DIR}
        COMMENT "Running clang-format")
elseif(CLANG_FORMAT_EXE)
    add_custom_target(format-check
        COMMAND ${CMAKE_COMMAND} -E echo
                "No C++ source files to format yet.")

    add_custom_target(format
        COMMAND ${CMAKE_COMMAND} -E echo
                "No C++ source files to format yet.")
else()
    add_custom_target(format-check
        COMMAND ${CMAKE_COMMAND} -E echo "clang-format was not found."
        COMMAND ${CMAKE_COMMAND} -E false)

    add_custom_target(format
        COMMAND ${CMAKE_COMMAND} -E echo "clang-format was not found."
        COMMAND ${CMAKE_COMMAND} -E false)
endif()

find_program(CLANG_TIDY_EXE NAMES clang-tidy clang-tidy.exe
             HINTS ${LUMEN_GROVE_LLVM_HINTS})

if(CLANG_TIDY_EXE AND LUMEN_GROVE_FORMAT_FILES
   AND CMAKE_GENERATOR MATCHES "Ninja|Makefiles")
    add_custom_target(lint
        COMMAND ${CLANG_TIDY_EXE} --quiet -p ${CMAKE_BINARY_DIR}
                ${LUMEN_GROVE_FORMAT_FILES}
        WORKING_DIRECTORY ${CMAKE_SOURCE_DIR}
        DEPENDS format-check
        COMMENT "Running clang-tidy")
elseif(CLANG_TIDY_EXE AND NOT LUMEN_GROVE_FORMAT_FILES)
    add_custom_target(lint
        COMMAND ${CMAKE_COMMAND} -E echo
                "No C++ source files to lint yet."
        DEPENDS format-check)
elseif(LUMEN_GROVE_ENABLE_CLANG_TIDY)
    message(FATAL_ERROR
            "LUMEN_GROVE_ENABLE_CLANG_TIDY is ON, but clang-tidy was not found.")
elseif(CLANG_TIDY_EXE)
    add_custom_target(lint
        COMMAND ${CMAKE_COMMAND} -E echo
                "Use Ninja or Makefiles for linting so compile_commands.json is available."
        COMMAND ${CMAKE_COMMAND} -E false
        DEPENDS format-check)
else()
    add_custom_target(lint
        COMMAND ${CMAKE_COMMAND} -E echo "clang-tidy was not found."
        COMMAND ${CMAKE_COMMAND} -E false
        DEPENDS format-check)
endif()
