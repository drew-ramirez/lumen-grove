set(LUMEN_GROVE_TEST_SOURCES
    tests/app/ApplicationTests.cpp
    tests/app/InputTests.cpp
    tests/app/TimeTests.cpp
    tests/assets/AssetManagerTests.cpp
    tests/assets/GltfLoaderTests.cpp
    tests/assets/ImageLoaderTests.cpp
    tests/assets/ObjLoaderTests.cpp
    tests/audio/AudioWorldTests.cpp
    tests/math/CameraTests.cpp
    tests/physics/PhysicsWorldTests.cpp
    tests/render/BatcherTests.cpp
    tests/render/CullingTests.cpp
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
    tests/scene/GameplayComponentTests.cpp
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

function(lumen_grove_add_test_suite target sources library shader_target)
    list(TRANSFORM sources PREPEND "${LUMEN_GROVE_SOURCE_DIR}/")
    add_executable(${target} ${sources})
    target_link_libraries(${target} PRIVATE Catch2::Catch2WithMain ${library})
    target_compile_definitions(${target} PRIVATE
        LG_SOURCE_DIR=\"${LUMEN_GROVE_SOURCE_DIR}\"
        LG_SHADER_DIR=\"${LUMEN_GROVE_BINARY_DIR}/shaders\")
    lumen_grove_apply_tool_compile_options(${target})
    lumen_grove_apply_runtime_output_directory(${target})
    add_dependencies(${target} ${shader_target})
    lumen_grove_register_format_files(${sources})

    if(LUMEN_GROVE_TEST_DLL_DIRS)
        catch_discover_tests(${target} DL_PATHS ${LUMEN_GROVE_TEST_DLL_DIRS})
    else()
        catch_discover_tests(${target})
    endif()
endfunction()

lumen_grove_add_test_suite(lumen_grove_tests
    "${LUMEN_GROVE_TEST_SOURCES}"
    lumen_grove::core
    compile_core_shaders)
add_dependencies(lumen_grove_tests lumen_grove_spacetime_data)

if(LUMEN_GROVE_BUILD_PLAYGROUND)
    set(LUMEN_GROVE_PLAYGROUND_TEST_SOURCES
        tests/app/MaterialViewerTests.cpp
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
        tests/render/AdvancedRasterPipelineTests.cpp
        tests/render/DenoisePassTests.cpp
        tests/render/GpuDrivenFeatureTests.cpp)
    lumen_grove_add_test_suite(lumen_playground_tests
        "${LUMEN_GROVE_PLAYGROUND_TEST_SOURCES}"
        lumen_grove::playground
        compile_shaders)
endif()

add_test(NAME lumen_grove_smoke COMMAND lumen_grove --smoke)
add_test(NAME lumen_grove_spacetime_smoke
    COMMAND lumen_grove --smoke --spacetime blackhole)
add_test(NAME lumen_grove_playable_room_smoke
    COMMAND lumen_grove --smoke --playable-room)
add_test(NAME shader_interface_manifest COMMAND lumen_grove_shader_validator)

set(LUMEN_GROVE_RUNTIME_TESTS
    lumen_grove_smoke lumen_grove_spacetime_smoke lumen_grove_playable_room_smoke
    shader_interface_manifest)
if(LUMEN_GROVE_ENABLE_GPU_TESTS)
    add_test(NAME lumen_validation_offscreen COMMAND lumen_validation --offscreen)
    add_test(NAME lumen_validation_windowed COMMAND lumen_validation --windowed)
    add_test(NAME lumen_validation_scene_switch COMMAND lumen_validation --scene-switch)
    add_test(NAME lumen_validation_spacetime_scene_switch
        COMMAND lumen_validation --scene-switch --spacetime lensing)
    set(LUMEN_GROVE_GPU_TESTS
        lumen_validation_offscreen lumen_validation_windowed
        lumen_validation_scene_switch lumen_validation_spacetime_scene_switch)
    set_tests_properties(${LUMEN_GROVE_GPU_TESTS}
        PROPERTIES
            WORKING_DIRECTORY "${LUMEN_GROVE_BINARY_DIR}"
            LABELS gpu
            RESOURCE_LOCK lumen_grove_gpu
            TIMEOUT 45)
    list(APPEND LUMEN_GROVE_RUNTIME_TESTS ${LUMEN_GROVE_GPU_TESTS})
endif()

if(LUMEN_GROVE_TEST_DLL_DIRS)
    set(LUMEN_GROVE_TEST_PATH_MODS)
    foreach(dll_dir IN LISTS LUMEN_GROVE_TEST_DLL_DIRS)
        # CTest applies prepends in order, so prepend the Debug directory last.
        list(PREPEND LUMEN_GROVE_TEST_PATH_MODS
            "PATH=path_list_prepend:${dll_dir}")
    endforeach()
    set_tests_properties(${LUMEN_GROVE_RUNTIME_TESTS}
        PROPERTIES ENVIRONMENT_MODIFICATION "${LUMEN_GROVE_TEST_PATH_MODS}")
endif()
