#include "render/DescriptorModel.hpp"

#include <catch2/catch_test_macros.hpp>

TEST_CASE("Descriptor model v1 set and binding constants are stable",
          "[render][descriptors]")
{
    REQUIRE(lg::render::descriptor_sets::global == 0);
    REQUIRE(lg::render::descriptor_sets::material == 1);
    REQUIRE(lg::render::descriptor_sets::object == 2);
    REQUIRE(lg::render::descriptor_sets::count == 3);

    REQUIRE(lg::render::descriptor_bindings::camera == 0);
    REQUIRE(lg::render::descriptor_bindings::lighting == 1);
    REQUIRE(lg::render::descriptor_bindings::shadow_data == 2);
    REQUIRE(lg::render::descriptor_bindings::shadow_map == 3);
    REQUIRE(lg::render::descriptor_bindings::material_data == 0);
    REQUIRE(lg::render::descriptor_bindings::base_color_texture == 1);
    REQUIRE(lg::render::descriptor_bindings::normal_texture == 2);
    REQUIRE(lg::render::descriptor_bindings::irradiance_map == 3);
    REQUIRE(lg::render::descriptor_bindings::prefiltered_environment == 4);
    REQUIRE(lg::render::descriptor_bindings::brdf_lut == 5);
    REQUIRE(lg::render::descriptor_bindings::metallic_roughness_texture == 6);
    REQUIRE(lg::render::descriptor_bindings::occlusion_texture == 7);
    REQUIRE(lg::render::descriptor_bindings::emissive_texture == 8);
    REQUIRE(lg::render::post_descriptor_bindings::scene_color == 0);
    REQUIRE(lg::render::post_descriptor_bindings::bloom_color == 1);
    REQUIRE(lg::render::post_descriptor_bindings::source_color == 0);
}
