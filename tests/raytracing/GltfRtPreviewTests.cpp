#include "raytracing/GltfRtPreview.hpp"

#include <catch2/catch_test_macros.hpp>

namespace {

[[nodiscard]] lg::rt::GltfRtSceneData make_preview_scene()
{
    lg::rt::GltfRtSceneData scene{};
    scene.meshes.push_back(lg::rt::GltfRtMeshRecord{
        .primitive_index = 0U,
        .material_index = 0U,
        .vertex_count = 3U,
        .index_count = 3U,
        .triangle_count = 1U,
    });
    scene.instances.push_back(lg::rt::GltfRtInstanceRecord{
        .node_index = 0U,
        .primitive_index = 0U,
        .blas_index = 0U,
        .material_index = 0U,
        .object_id = 1U,
    });
    return scene;
}

[[nodiscard]] lg::rt::RayTracingCapabilities pipeline_capabilities()
{
    lg::rt::RayTracingCapabilities capabilities{};
    capabilities.extensions.acceleration_structure = true;
    capabilities.extensions.buffer_device_address = true;
    capabilities.extensions.ray_tracing_pipeline = true;
    capabilities.extensions.deferred_host_operations = true;
    capabilities.extensions.spirv_1_4 = true;
    capabilities.extensions.shader_float_controls = true;
    capabilities.features.acceleration_structure = true;
    capabilities.features.buffer_device_address = true;
    capabilities.features.ray_tracing_pipeline = true;
    capabilities.limits.shader_group_handle_size = 32U;
    capabilities.limits.shader_group_handle_alignment = 32U;
    capabilities.limits.shader_group_base_alignment = 64U;
    capabilities.limits.max_ray_recursion_depth = 2U;
    return capabilities;
}

} // namespace

TEST_CASE("glTF path preview works when hardware RT is forced off",
          "[raytracing][gltf][preview]")
{
    lg::rt::RayTracingCapabilities capabilities{};
    capabilities.compute_path_tracer_available = true;
    capabilities.force_disabled = true;

    const auto plan = lg::rt::plan_gltf_rt_preview_mode(
        capabilities,
        make_preview_scene(),
        lg::rt::GltfRtPreviewRequest{
            .requested_mode = lg::rt::GltfRtPreviewMode::compute_path_traced,
        });

    REQUIRE(plan.selected_mode ==
            lg::rt::GltfRtPreviewMode::compute_path_traced);
    REQUIRE(plan.use_compute_path_tracer);
    REQUIRE_FALSE(plan.use_rt_pipeline);
    REQUIRE_FALSE(plan.use_ray_query);
}

TEST_CASE("glTF RT primary preview falls back when pipeline is unavailable",
          "[raytracing][gltf][preview]")
{
    lg::rt::RayTracingCapabilities capabilities{};
    capabilities.compute_path_tracer_available = true;
    capabilities.force_disabled = true;

    const auto plan = lg::rt::plan_gltf_rt_preview_mode(
        capabilities,
        make_preview_scene(),
        lg::rt::GltfRtPreviewRequest{
            .requested_mode = lg::rt::GltfRtPreviewMode::ray_traced_primary,
            .fallback = lg::rt::GltfRtPreviewFallback::compute_path_traced,
        });

    REQUIRE(plan.selected_mode ==
            lg::rt::GltfRtPreviewMode::compute_path_traced);
    REQUIRE(plan.use_compute_path_tracer);
    REQUIRE_FALSE(plan.warnings.empty());
}

TEST_CASE("glTF hybrid preview selects ray query when available",
          "[raytracing][gltf][preview]")
{
    auto capabilities = pipeline_capabilities();
    capabilities.extensions.ray_query = true;
    capabilities.features.ray_query = true;

    const auto plan = lg::rt::plan_gltf_rt_preview_mode(
        capabilities,
        make_preview_scene(),
        lg::rt::GltfRtPreviewRequest{
            .requested_mode = lg::rt::GltfRtPreviewMode::hybrid_ray_query,
        });

    REQUIRE(plan.selected_mode == lg::rt::GltfRtPreviewMode::hybrid_ray_query);
    REQUIRE(plan.use_ray_query);
    REQUIRE_FALSE(plan.use_rt_pipeline);
    REQUIRE_FALSE(plan.use_compute_path_tracer);
}

TEST_CASE(
    "glTF preview transitions reset only path history when switching modes",
    "[raytracing][gltf][preview]")
{
    const auto into_path = lg::rt::evaluate_gltf_rt_preview_transition(
        lg::rt::GltfRtPreviewMode::raster,
        lg::rt::GltfRtPreviewMode::compute_path_traced);
    REQUIRE(into_path.reset_path_trace_history);
    REQUIRE_FALSE(into_path.rebuild_rt_scene);
    REQUIRE(into_path.preserve_raster_pipeline);

    const auto rt_material_change = lg::rt::evaluate_gltf_rt_preview_transition(
        lg::rt::GltfRtPreviewMode::raster,
        lg::rt::GltfRtPreviewMode::ray_traced_primary,
        false,
        true);
    REQUIRE(rt_material_change.reset_path_trace_history);
    REQUIRE(rt_material_change.rebuild_rt_scene);
    REQUIRE(rt_material_change.preserve_raster_pipeline);
}
