#include "vk/ShaderInterface.hpp"

#include <catch2/catch_test_macros.hpp>

#include <string>

TEST_CASE("Shader interface scanner resolves macro-backed bindings",
          "[vk][shader-interface]")
{
    const std::string vertex = R"(
#version 450
#define LG_SET_GLOBAL 0
#define LG_BINDING_CAMERA 0
layout(location = 0) in vec3 inPosition;
layout(set = LG_SET_GLOBAL, binding = LG_BINDING_CAMERA) uniform CameraBlock {
    mat4 viewProjection;
} cameraData;
layout(push_constant) uniform ObjectPushConstants {
    mat4 model;
} objectData;
)";

    const auto scan =
        lg::vk::scan_shader_source_text(vertex, VK_SHADER_STAGE_VERTEX_BIT);

    REQUIRE(scan.descriptors.size() == 1);
    CHECK(scan.descriptors.front().set == 0);
    CHECK(scan.descriptors.front().binding == 0);
    CHECK(scan.descriptors.front().descriptor_type ==
          VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER);
    CHECK(scan.descriptors.front().stages == VK_SHADER_STAGE_VERTEX_BIT);
    CHECK(scan.descriptors.front().name == "CameraBlock");

    REQUIRE(scan.push_constants.size() == 1);
    CHECK(scan.push_constants.front().name == "ObjectPushConstants");
    CHECK(scan.push_constants.front().stages == VK_SHADER_STAGE_VERTEX_BIT);

    REQUIRE(scan.vertex_inputs.size() == 1);
    CHECK(scan.vertex_inputs.front().location == 0);
    CHECK(scan.vertex_inputs.front().name == "inPosition");
}