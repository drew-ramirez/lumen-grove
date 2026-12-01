function(lumen_grove_add_module target module)
    set(sources ${ARGN})
    list(TRANSFORM sources PREPEND "${LUMEN_GROVE_SOURCE_DIR}/")
    add_library(${target} STATIC ${sources})
    add_library(lg::${module} ALIAS ${target})
    target_include_directories(${target} PUBLIC "${LUMEN_GROVE_SOURCE_DIR}/src")
    target_compile_features(${target} PUBLIC cxx_std_20)
    lumen_grove_apply_core_compile_options(${target})
    lumen_grove_register_format_files(${sources})
endfunction()

lumen_grove_add_module(lg_core core
    src/app/Input.cpp
    src/app/Input.hpp
    src/app/Time.cpp
    src/app/Time.hpp
    src/assets/AssetPaths.cpp
    src/assets/AssetPaths.hpp
    src/core/Logger.cpp
    src/core/Logger.hpp
    src/core/Math.hpp
    src/core/PathText.hpp
    src/platform/SceneFileDialog.cpp
    src/platform/SceneFileDialog.hpp
    src/platform/Window.cpp
    src/platform/Window.hpp
    src/render/Handle.hpp)
target_include_directories(lg_core PRIVATE "${LUMEN_GROVE_BINARY_DIR}/generated")
target_compile_definitions(lg_core PUBLIC
    GLFW_INCLUDE_NONE
    GLM_FORCE_DEPTH_ZERO_TO_ONE
    GLM_FORCE_RADIANS)
target_link_libraries(lg_core PUBLIC glm::glm spdlog::spdlog PRIVATE glfw)
if(WIN32)
    target_link_libraries(lg_core PRIVATE comdlg32)
endif()

lumen_grove_add_module(lg_rhi rhi
    src/render/DescriptorModel.hpp
    src/render/RenderState.cpp
    src/render/RenderState.hpp
    src/vk/Buffer.cpp
    src/vk/Buffer.hpp
    src/vk/Commands.cpp
    src/vk/Commands.hpp
    src/vk/DebugUtils.cpp
    src/vk/DebugUtils.hpp
    src/vk/DeletionQueue.hpp
    src/vk/Descriptor.cpp
    src/vk/Descriptor.hpp
    src/vk/Device.cpp
    src/vk/Device.hpp
    src/vk/FrameContext.hpp
    src/vk/Image.cpp
    src/vk/Image.hpp
    src/vk/Memory.cpp
    src/vk/Memory.hpp
    src/vk/Pipeline.cpp
    src/vk/Pipeline.hpp
    src/vk/PipelineCache.cpp
    src/vk/PipelineCache.hpp
    src/vk/ShaderInterface.cpp
    src/vk/ShaderInterface.hpp
    src/vk/ShaderModule.cpp
    src/vk/ShaderModule.hpp
    src/vk/Swapchain.cpp
    src/vk/Swapchain.hpp
    src/vk/Sync.cpp
    src/vk/Sync.hpp
    src/vk/UploadContext.cpp
    src/vk/UploadContext.hpp
    src/vk/Validation.hpp
    src/vk/Volk.cpp
    src/vk/VulkanContext.cpp
    src/vk/VulkanContext.hpp)
target_compile_definitions(lg_rhi PUBLIC
    VOLK_NAMESPACE
    VK_NO_PROTOTYPES
    VMA_DYNAMIC_VULKAN_FUNCTIONS=1
    VMA_STATIC_VULKAN_FUNCTIONS=0)
target_link_libraries(lg_rhi
    PUBLIC
        lg::core
        vk-bootstrap::vk-bootstrap
        volk::volk_headers
        GPUOpen::VulkanMemoryAllocator
    PRIVATE
        glfw
        Vulkan::Vulkan
        unofficial::spirv-reflect)

lumen_grove_add_module(lg_scene scene
    src/render/DrawPacket.hpp
    src/render/Lighting.cpp
    src/render/Lighting.hpp
    src/render/Materials.hpp
    src/scene/Components.hpp
    src/scene/GameplayComponents.hpp
    src/scene/GameplayComponentJson.cpp
    src/scene/GameplayComponentJson.hpp
    src/scene/Scene.cpp
    src/scene/Scene.hpp
    src/scene/SceneAssetCatalog.hpp
    src/scene/SceneSerializer.cpp
    src/scene/SceneSerializer.hpp
    src/scene/Transform.cpp
    src/scene/Transform.hpp)
target_link_libraries(lg_scene PUBLIC lg::core PRIVATE nlohmann_json::nlohmann_json)

lumen_grove_add_module(lg_geometry geometry
    src/render/Bounds.cpp
    src/render/Bounds.hpp
    src/render/Mesh.cpp
    src/render/Mesh.hpp
    src/render/TangentBuilder.cpp
    src/render/TangentBuilder.hpp)
target_link_libraries(lg_geometry PUBLIC lg::rhi PRIVATE mikktspace::mikktspace)

lumen_grove_add_module(lg_assets assets
    src/assets/AssetManager.cpp
    src/assets/AssetManager.hpp
    src/assets/DdsLoader.cpp
    src/assets/DdsLoader.hpp
    src/assets/GltfLoader.cpp
    src/assets/GltfLoader.hpp
    src/assets/ImageLoader.cpp
    src/assets/ImageLoader.hpp
    src/assets/ObjLoader.cpp
    src/assets/ObjLoader.hpp
    src/assets/SceneAssetLoader.cpp
    src/assets/SceneAssetLoader.hpp
    src/render/Texture.cpp
    src/render/Texture.hpp)
target_include_directories(lg_assets PRIVATE ${Stb_INCLUDE_DIR})
target_link_libraries(lg_assets
    PUBLIC lg::geometry lg::rhi lg::scene
    PRIVATE fastgltf::fastgltf meshoptimizer::meshoptimizer tinyobjloader::tinyobjloader)

lumen_grove_add_module(lg_compute compute
    src/compute/Boids.cpp
    src/compute/Boids.hpp
    src/compute/BufferUpdate.cpp
    src/compute/BufferUpdate.hpp
    src/compute/Cloth.cpp
    src/compute/Cloth.hpp
    src/compute/ComputeImage.cpp
    src/compute/ComputeImage.hpp
    src/compute/ComputePipeline.cpp
    src/compute/ComputePipeline.hpp
    src/compute/Dispatch.cpp
    src/compute/Dispatch.hpp
    src/compute/Field.cpp
    src/compute/Field.hpp
    src/compute/ParticleSim.cpp
    src/compute/ParticleSim.hpp
    src/compute/QueuePolicy.cpp
    src/compute/QueuePolicy.hpp
    src/compute/SimulationControls.cpp
    src/compute/SimulationControls.hpp
    src/compute/SpatialHash.cpp
    src/compute/SpatialHash.hpp
    src/compute/StorageBuffer.cpp
    src/compute/StorageBuffer.hpp
    src/compute/Terrain.cpp
    src/compute/Terrain.hpp)
target_link_libraries(lg_compute PUBLIC lg::rhi)

lumen_grove_add_module(lg_spacetime spacetime
    src/spacetime/AccretionDisk.cpp
    src/spacetime/AccretionDisk.hpp
    src/spacetime/BlackHoleCpuTracer.cpp
    src/spacetime/BlackHoleCpuTracer.hpp
    src/spacetime/GeodesicLut.cpp
    src/spacetime/GeodesicLut.hpp
    src/spacetime/Integrator.cpp
    src/spacetime/Integrator.hpp
    src/spacetime/Kerr.cpp
    src/spacetime/Kerr.hpp
    src/spacetime/LensingToy.cpp
    src/spacetime/LensingToy.hpp
    src/spacetime/NBody.cpp
    src/spacetime/NBody.hpp
    src/spacetime/Observer.cpp
    src/spacetime/Observer.hpp
    src/spacetime/Schwarzschild.cpp
    src/spacetime/Schwarzschild.hpp
    src/spacetime/Spacetime.cpp
    src/spacetime/Spacetime.hpp
    src/spacetime/SpacetimeDebug.cpp
    src/spacetime/SpacetimeDebug.hpp
    src/spacetime/StarfieldCubemap.cpp
    src/spacetime/StarfieldCubemap.hpp
    src/spacetime/TovSolver.cpp
    src/spacetime/TovSolver.hpp)
target_link_libraries(lg_spacetime PUBLIC lg::core)

lumen_grove_add_module(lg_render render
    src/passes/BloomPass.cpp
    src/passes/BloomPass.hpp
    src/passes/ClearPass.cpp
    src/passes/ClearPass.hpp
    src/passes/ComputeImagePass.cpp
    src/passes/ComputeImagePass.hpp
    src/passes/MeshPass.cpp
    src/passes/MeshPass.hpp
    src/passes/ParticlePass.cpp
    src/passes/ParticlePass.hpp
    src/passes/PathTracePass.cpp
    src/passes/PathTracePass.hpp
    src/passes/ShadowPass.cpp
    src/passes/ShadowPass.hpp
    src/passes/SkyboxPass.cpp
    src/passes/SkyboxPass.hpp
    src/passes/SpacetimePass.cpp
    src/passes/SpacetimePass.hpp
    src/passes/ToneMapPass.cpp
    src/passes/ToneMapPass.hpp
    src/passes/TrianglePass.cpp
    src/passes/TrianglePass.hpp
    src/raytracing/PathTracer.hpp
    src/render/Batcher.cpp
    src/render/Batcher.hpp
    src/render/Camera.cpp
    src/render/Camera.hpp
    src/render/Culling.cpp
    src/render/Culling.hpp
    src/render/EnvironmentLighting.cpp
    src/render/EnvironmentLighting.hpp
    src/render/GpuScene.cpp
    src/render/GpuScene.hpp
    src/render/IblBake.cpp
    src/render/IblBake.hpp
    src/render/RenderFeatures.hpp
    src/render/RenderGraph.cpp
    src/render/RenderGraph.hpp
    src/render/RenderTargets.hpp
    src/render/ShadowConfig.cpp
    src/render/ShadowConfig.hpp)
target_link_libraries(lg_render
    PUBLIC lg::assets lg::compute lg::geometry lg::rhi lg::scene lg::spacetime)

lumen_grove_add_module(lg_profiler profiler
    src/tools/GpuProfiler.cpp
    src/tools/GpuProfiler.hpp)
target_link_libraries(lg_profiler PUBLIC lg::rhi)

lumen_grove_add_module(lg_editor_ui editor_ui
    src/render/DebugPlaygroundPanel.cpp
    src/render/DebugPlaygroundPanel.hpp
    src/render/DebugProfilerPanel.cpp
    src/render/DebugProfilerPanel.hpp
    src/render/SceneInspectorPanel.cpp
    src/render/SceneInspectorPanel.hpp
    src/render/SceneWorkspacePanel.cpp
    src/render/SceneWorkspacePanel.hpp
    src/render/ImGuiLayer.cpp
    src/render/ImGuiLayer.hpp
    src/render/LightGizmos.cpp
    src/render/LightGizmos.hpp
    src/render/RendererStats.hpp)
target_link_libraries(lg_editor_ui
    PUBLIC lg::assets lg::compute lg::profiler lg::render
    PRIVATE glfw imgui::imgui)

lumen_grove_add_module(lg_physics physics
    src/physics/PhysicsWorld.cpp
    src/physics/PhysicsWorld.hpp)
target_link_libraries(lg_physics PUBLIC lg::scene PRIVATE Jolt::Jolt)
if(MSVC)
    target_compile_options(lg_physics PRIVATE /GR-)
else()
    target_compile_options(lg_physics PRIVATE -fno-rtti)
endif()

lumen_grove_add_module(lg_audio audio
    src/audio/AudioWorld.cpp
    src/audio/AudioWorld.hpp)
target_link_libraries(lg_audio PUBLIC lg::scene PRIVATE miniaudio::miniaudio)

lumen_grove_add_module(lumen_grove_core runtime
    src/app/Application.cpp
    src/app/Application.hpp
    src/app/MaterialViewer.cpp
    src/app/MaterialViewer.hpp
    src/gameplay/RoomGameplay.cpp
    src/gameplay/RoomGameplay.hpp
    src/render/Renderer.cpp
    src/render/Renderer.hpp)
add_library(lumen_grove::core ALIAS lumen_grove_core)
target_link_libraries(lumen_grove_core
    PUBLIC lg::audio lg::editor_ui lg::physics lg::profiler lg::render)
target_compile_definitions(lumen_grove_core PRIVATE LG_BUILD_VERSION="${PROJECT_VERSION}")

set(LUMEN_GROVE_APP_SOURCE "${LUMEN_GROVE_SOURCE_DIR}/src/main.cpp")
set(LUMEN_GROVE_SHADER_VALIDATOR_SOURCE "${LUMEN_GROVE_SOURCE_DIR}/src/tools/validate_shaders.cpp")

add_executable(lumen_grove "${LUMEN_GROVE_APP_SOURCE}")
if(WIN32)
    enable_language(RC)
    target_sources(lumen_grove PRIVATE
        platform/LumenGrove.rc
        platform/LumenGrove.ico)
endif()
target_link_libraries(lumen_grove PRIVATE lg::runtime)
lumen_grove_apply_tool_compile_options(lumen_grove)
lumen_grove_apply_runtime_output_directory(lumen_grove)
add_dependencies(lumen_grove compile_core_shaders)

add_executable(lumen_grove_shader_validator "${LUMEN_GROVE_SHADER_VALIDATOR_SOURCE}")
target_link_libraries(lumen_grove_shader_validator PRIVATE lg::rhi)
lumen_grove_apply_tool_compile_options(lumen_grove_shader_validator)
lumen_grove_apply_runtime_output_directory(lumen_grove_shader_validator)
add_dependencies(lumen_grove_shader_validator compile_shaders)

lumen_grove_register_format_files(
    "${LUMEN_GROVE_APP_SOURCE}"
    "${LUMEN_GROVE_SHADER_VALIDATOR_SOURCE}")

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
