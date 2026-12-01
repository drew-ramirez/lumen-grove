set(LUMEN_GROVE_CORE_SOURCES
    src/app/Application.cpp
    src/app/Input.cpp
    src/app/MaterialViewer.cpp
    src/app/Time.cpp
    src/assets/AssetManager.cpp
    src/assets/AssetPaths.cpp
    src/assets/DdsLoader.cpp
    src/assets/GltfLoader.cpp
    src/assets/ImageLoader.cpp
    src/assets/ObjLoader.cpp
    src/assets/SceneAssetLoader.cpp
    src/compute/Boids.cpp
    src/compute/Cloth.cpp
    src/compute/Dispatch.cpp
    src/compute/Field.cpp
    src/compute/ComputePipeline.cpp
    src/compute/ComputeImage.cpp
    src/compute/BufferUpdate.cpp
    src/compute/ParticleSim.cpp
    src/compute/QueuePolicy.cpp
    src/compute/SpatialHash.cpp
    src/compute/StorageBuffer.cpp
    src/compute/Terrain.cpp
    src/compute/SimulationControls.cpp
    src/core/Logger.cpp
    src/passes/BloomPass.cpp
    src/passes/ComputeImagePass.cpp
    src/passes/ClearPass.cpp
    src/passes/MeshPass.cpp
    src/passes/ParticlePass.cpp
    src/passes/ShadowPass.cpp
    src/passes/SkyboxPass.cpp
    src/passes/ToneMapPass.cpp
    src/passes/TrianglePass.cpp
    src/platform/Window.cpp
    src/render/Batcher.cpp
    src/render/Bounds.cpp
    src/render/Camera.cpp
    src/render/EnvironmentLighting.cpp
    src/render/IblBake.cpp
    src/render/Culling.cpp
    src/render/GpuScene.cpp
    src/render/ImGuiLayer.cpp
    src/render/LightGizmos.cpp
    src/render/Lighting.cpp
    src/render/Mesh.cpp
    src/render/Renderer.cpp
    src/render/RenderGraph.cpp
    src/render/RenderState.cpp
    src/render/ShadowConfig.cpp
    src/render/TangentBuilder.cpp
    src/render/Texture.cpp
    src/scene/Scene.cpp
    src/scene/GameplayComponentJson.cpp
    src/scene/SceneSerializer.cpp
    src/scene/Transform.cpp
    src/tools/GpuProfiler.cpp
    src/vk/Buffer.cpp
    src/vk/Commands.cpp
    src/vk/DebugUtils.cpp
    src/vk/Descriptor.cpp
    src/vk/Device.cpp
    src/vk/Image.cpp
    src/vk/Memory.cpp
    src/vk/Pipeline.cpp
    src/vk/PipelineCache.cpp
    src/vk/ShaderInterface.cpp
    src/vk/ShaderModule.cpp
    src/vk/Swapchain.cpp
    src/vk/Sync.cpp
    src/vk/UploadContext.cpp
    src/vk/Volk.cpp
    src/vk/VulkanContext.cpp)

set(LUMEN_GROVE_CORE_HEADERS
    src/app/Application.hpp
    src/app/Input.hpp
    src/app/MaterialViewer.hpp
    src/app/Time.hpp
    src/assets/AssetManager.hpp
    src/assets/AssetPaths.hpp
    src/assets/DdsLoader.hpp
    src/assets/GltfLoader.hpp
    src/assets/ImageLoader.hpp
    src/assets/ObjLoader.hpp
    src/assets/SceneAssetLoader.hpp
    src/compute/Boids.hpp
    src/compute/Cloth.hpp
    src/compute/Dispatch.hpp
    src/compute/Field.hpp
    src/compute/ComputePipeline.hpp
    src/compute/ComputeImage.hpp
    src/compute/BufferUpdate.hpp
    src/compute/ParticleSim.hpp
    src/compute/QueuePolicy.hpp
    src/compute/SpatialHash.hpp
    src/compute/StorageBuffer.hpp
    src/compute/Terrain.hpp
    src/compute/SimulationControls.hpp
    src/core/Logger.hpp
    src/core/Math.hpp
    src/core/PathText.hpp
    src/passes/BloomPass.hpp
    src/passes/ComputeImagePass.hpp
    src/passes/ClearPass.hpp
    src/passes/MeshPass.hpp
    src/passes/ParticlePass.hpp
    src/passes/ShadowPass.hpp
    src/passes/SkyboxPass.hpp
    src/passes/ToneMapPass.hpp
    src/passes/TrianglePass.hpp
    src/platform/Window.hpp
    src/render/Batcher.hpp
    src/render/Bounds.hpp
    src/render/Camera.hpp
    src/render/EnvironmentLighting.hpp
    src/render/IblBake.hpp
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
    src/render/RenderFeatures.hpp
    src/render/RenderTargets.hpp
    src/render/Renderer.hpp
    src/render/RendererStats.hpp
    src/render/RenderGraph.hpp
    src/render/RenderState.hpp
    src/render/ShadowConfig.hpp
    src/render/TangentBuilder.hpp
    src/render/Texture.hpp
    src/scene/Scene.hpp
    src/scene/Components.hpp
    src/scene/GameplayComponents.hpp
    src/scene/GameplayComponentJson.hpp
    src/scene/SceneAssetCatalog.hpp
    src/scene/SceneSerializer.hpp
    src/scene/Transform.hpp
    src/tools/GpuProfiler.hpp
    src/vk/Buffer.hpp
    src/vk/Commands.hpp
    src/vk/DebugUtils.hpp
    src/vk/DeletionQueue.hpp
    src/vk/Descriptor.hpp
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
    src/vk/UploadContext.hpp
    src/vk/Validation.hpp
    src/vk/VulkanContext.hpp)

set(LUMEN_GROVE_APP_SOURCES src/main.cpp)
set(LUMEN_GROVE_SHADER_VALIDATOR_SOURCES src/tools/validate_shaders.cpp)

list(TRANSFORM LUMEN_GROVE_CORE_SOURCES PREPEND "${LUMEN_GROVE_SOURCE_DIR}/")
list(TRANSFORM LUMEN_GROVE_CORE_HEADERS PREPEND "${LUMEN_GROVE_SOURCE_DIR}/")
list(TRANSFORM LUMEN_GROVE_APP_SOURCES PREPEND "${LUMEN_GROVE_SOURCE_DIR}/")
list(TRANSFORM LUMEN_GROVE_SHADER_VALIDATOR_SOURCES
     PREPEND "${LUMEN_GROVE_SOURCE_DIR}/")

add_library(lumen_grove_core STATIC
    ${LUMEN_GROVE_CORE_SOURCES}
    ${LUMEN_GROVE_CORE_HEADERS})
add_library(lumen_grove::core ALIAS lumen_grove_core)

target_include_directories(lumen_grove_core
    PUBLIC
        ${LUMEN_GROVE_SOURCE_DIR}/src
    PRIVATE
        ${Stb_INCLUDE_DIR})

target_compile_definitions(lumen_grove_core
    PUBLIC
        GLFW_INCLUDE_NONE
        LG_ASSET_DIR=\"${LUMEN_GROVE_SOURCE_DIR}/assets\"
        GLM_FORCE_DEPTH_ZERO_TO_ONE
        GLM_FORCE_RADIANS
        LG_SOURCE_DIR=\"${LUMEN_GROVE_SOURCE_DIR}\"
        LG_SHADER_DIR=\"${LUMEN_GROVE_BINARY_DIR}/shaders\"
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
        Vulkan::Vulkan
    PRIVATE
        meshoptimizer::meshoptimizer
        mikktspace::mikktspace
        nlohmann_json::nlohmann_json
        unofficial::spirv-reflect)

lumen_grove_apply_core_compile_options(lumen_grove_core)

add_executable(lumen_grove ${LUMEN_GROVE_APP_SOURCES})
target_link_libraries(lumen_grove PRIVATE lumen_grove::core)
lumen_grove_apply_tool_compile_options(lumen_grove)
lumen_grove_apply_runtime_output_directory(lumen_grove)
add_dependencies(lumen_grove compile_core_shaders)

add_executable(lumen_grove_shader_validator
    ${LUMEN_GROVE_SHADER_VALIDATOR_SOURCES})
target_link_libraries(lumen_grove_shader_validator PRIVATE lumen_grove::core)
lumen_grove_apply_tool_compile_options(lumen_grove_shader_validator)
lumen_grove_apply_runtime_output_directory(lumen_grove_shader_validator)
add_dependencies(lumen_grove_shader_validator compile_shaders)

lumen_grove_register_format_files(
    ${LUMEN_GROVE_CORE_SOURCES}
    ${LUMEN_GROVE_CORE_HEADERS}
    ${LUMEN_GROVE_APP_SOURCES}
    ${LUMEN_GROVE_SHADER_VALIDATOR_SOURCES})

if(LUMEN_GROVE_BUILD_PLAYGROUND)
    set(LUMEN_GROVE_PLAYGROUND_SOURCES
        src/compute/Sdf.cpp
        src/compute/GpuCulling.cpp
        src/passes/CascadedShadowPass.cpp
        src/passes/DenoisePass.cpp
        src/passes/ClusteredLightingPass.cpp
        src/passes/DepthPrepass.cpp
        src/passes/ForwardPlusPass.cpp
        src/passes/GBufferPass.cpp
        src/passes/SsaoPass.cpp
        src/passes/SsrPass.cpp
        src/passes/TransparentPass.cpp
        src/passes/VelocityPass.cpp
        src/passes/VolumetricFogPass.cpp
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
        src/render/Transparency.cpp
        src/vk/DescriptorIndexing.cpp
        src/playground/CpuRaytrace.cpp)

    set(LUMEN_GROVE_PLAYGROUND_HEADERS
        src/compute/Sdf.hpp
        src/compute/GpuCulling.hpp
        src/passes/CascadedShadowPass.hpp
        src/passes/DenoisePass.hpp
        src/passes/ClusteredLightingPass.hpp
        src/passes/DepthPrepass.hpp
        src/passes/ForwardPlusPass.hpp
        src/passes/GBufferPass.hpp
        src/passes/SsaoPass.hpp
        src/passes/SsrPass.hpp
        src/passes/TransparentPass.hpp
        src/passes/VelocityPass.hpp
        src/passes/VolumetricFogPass.hpp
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
        src/render/Transparency.hpp
        src/vk/DescriptorIndexing.hpp
        src/playground/CpuRaytrace.hpp)

    list(TRANSFORM LUMEN_GROVE_PLAYGROUND_SOURCES
         PREPEND "${LUMEN_GROVE_SOURCE_DIR}/")
    list(TRANSFORM LUMEN_GROVE_PLAYGROUND_HEADERS
         PREPEND "${LUMEN_GROVE_SOURCE_DIR}/")

    add_library(lumen_playground_lib STATIC
        ${LUMEN_GROVE_PLAYGROUND_SOURCES}
        ${LUMEN_GROVE_PLAYGROUND_HEADERS})
    add_library(lumen_grove::playground ALIAS lumen_playground_lib)
    target_link_libraries(lumen_playground_lib PUBLIC lumen_grove::core)
    lumen_grove_apply_core_compile_options(lumen_playground_lib)
    lumen_grove_register_format_files(
        ${LUMEN_GROVE_PLAYGROUND_SOURCES}
        ${LUMEN_GROVE_PLAYGROUND_HEADERS})
endif()
