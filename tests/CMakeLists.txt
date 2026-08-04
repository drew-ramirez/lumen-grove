set(LUMEN_GROVE_TEST_SOURCES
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
    tests/spacetime/BlackHoleTests.cpp
    tests/spacetime/DataContractTests.cpp
    tests/spacetime/IntegratorTests.cpp
    tests/spacetime/LensingToyTests.cpp
    tests/spacetime/SpacetimeTests.cpp
    tests/vk/DeletionQueueTests.cpp
    tests/vk/ShaderInterfaceTests.cpp)

list(TRANSFORM LUMEN_GROVE_TEST_SOURCES PREPEND "${LUMEN_GROVE_SOURCE_DIR}/")

add_executable(lumen_grove_tests ${LUMEN_GROVE_TEST_SOURCES})
target_link_libraries(lumen_grove_tests
    PRIVATE
        Catch2::Catch2WithMain
        lumen_grove::core)
lumen_grove_apply_tool_compile_options(lumen_grove_tests)
lumen_grove_apply_runtime_output_directory(lumen_grove_tests)
add_dependencies(lumen_grove_tests compile_shaders)

include(Catch)

set(LUMEN_GROVE_TEST_DLL_DIRS)
if(DEFINED VCPKG_INSTALLED_DIR AND DEFINED VCPKG_TARGET_TRIPLET)
    if(CMAKE_BUILD_TYPE STREQUAL "Debug")
        list(APPEND LUMEN_GROVE_TEST_DLL_DIRS
            "${VCPKG_INSTALLED_DIR}/${VCPKG_TARGET_TRIPLET}/debug/bin")
    endif()
    list(APPEND LUMEN_GROVE_TEST_DLL_DIRS
        "${VCPKG_INSTALLED_DIR}/${VCPKG_TARGET_TRIPLET}/bin")
endif()

if(LUMEN_GROVE_TEST_DLL_DIRS)
    catch_discover_tests(lumen_grove_tests
        DL_PATHS ${LUMEN_GROVE_TEST_DLL_DIRS})
else()
    catch_discover_tests(lumen_grove_tests)
endif()

add_test(NAME lumen_grove_smoke COMMAND lumen_grove --smoke)
add_test(NAME shader_interface_manifest COMMAND lumen_grove_shader_validator)

if(LUMEN_GROVE_TEST_DLL_DIRS)
    set(LUMEN_GROVE_TEST_PATH_MODS)
    foreach(dll_dir IN LISTS LUMEN_GROVE_TEST_DLL_DIRS)
        list(APPEND LUMEN_GROVE_TEST_PATH_MODS
            "PATH=path_list_prepend:${dll_dir}")
    endforeach()
    set_tests_properties(lumen_grove_smoke shader_interface_manifest
        PROPERTIES ENVIRONMENT_MODIFICATION "${LUMEN_GROVE_TEST_PATH_MODS}")
endif()

lumen_grove_register_format_files(${LUMEN_GROVE_TEST_SOURCES})
