#include "vk/ShaderInterface.hpp"

#include <catch2/catch_test_macros.hpp>

#include <array>
#include <string>

TEST_CASE("Shader interface scanner validates manifest bindings",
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
    const lg::vk::ShaderInterfaceSpec spec{
        .name = "unit shader",
        .descriptors = {{0,
                         0,
                         VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER,
                         VK_SHADER_STAGE_VERTEX_BIT,
                         "camera"}},
        .push_constants = {{VK_SHADER_STAGE_VERTEX_BIT,
                            64,
                            "ObjectPushConstants"}},
        .vertex_inputs = {{0, VK_FORMAT_R32G32B32_SFLOAT, "inPosition"}},
    };

    const std::array scans{scan};
    const auto diagnostics = lg::vk::validate_shader_interface(spec, scans);

    REQUIRE(diagnostics.empty());
}

TEST_CASE("Shader interface validator reports changed binding",
          "[vk][shader-interface]")
{
    const std::string fragment = R"(
#version 450
#define LG_SET_GLOBAL 0
#define LG_BINDING_CAMERA 0
layout(set = LG_SET_GLOBAL, binding = 7) uniform CameraBlock {
    mat4 viewProjection;
} cameraData;
layout(location = 0) out vec4 outColor;
)";
    const auto scan =
        lg::vk::scan_shader_source_text(fragment, VK_SHADER_STAGE_FRAGMENT_BIT);
    const lg::vk::ShaderInterfaceSpec spec{
        .name = "bad shader",
        .descriptors = {{0,
                         0,
                         VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER,
                         VK_SHADER_STAGE_FRAGMENT_BIT,
                         "camera"}},
    };

    const std::array scans{scan};
    const auto diagnostics = lg::vk::validate_shader_interface(spec, scans);

    REQUIRE_FALSE(diagnostics.empty());
    REQUIRE(diagnostics.front().find("camera") != std::string::npos);
    REQUIRE(diagnostics.front().find("0:0") != std::string::npos);
}
