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

TEST_CASE("Shader interface scanner recognizes compute storage image",
          "[vk][shader-interface][compute]")
{
    const std::string compute = R"(
#version 450
layout(local_size_x = 16, local_size_y = 16, local_size_z = 1) in;
layout(set = 0, binding = 0, rgba16f) uniform image2D outImage;
layout(push_constant) uniform ComputeImagePushConstants {
    uvec2 extent;
    float timeSeconds;
    uint mode;
} params;
)";
    const auto scan =
        lg::vk::scan_shader_source_text(compute, VK_SHADER_STAGE_COMPUTE_BIT);
    const auto spec = lg::vk::make_compute_image_shader_spec();

    const std::array scans{scan};
    const auto diagnostics = lg::vk::validate_shader_interface(spec, scans);

    REQUIRE(diagnostics.empty());
    REQUIRE(scan.descriptors.front().descriptor_type ==
            VK_DESCRIPTOR_TYPE_STORAGE_IMAGE);
}

TEST_CASE("Shader interface scanner recognizes std430 storage buffers",
          "[vk][shader-interface][compute]")
{
    const std::string compute = R"(
#version 450
#define LG_SET_COMPUTE 0
#define LG_BINDING_PARTICLES 2
layout(local_size_x = 64) in;
layout(std430, set = LG_SET_COMPUTE, binding = LG_BINDING_PARTICLES) buffer ParticleBuffer {
    vec4 positions[];
} particles;
)";
    const auto scan =
        lg::vk::scan_shader_source_text(compute, VK_SHADER_STAGE_COMPUTE_BIT);

    REQUIRE(scan.descriptors.size() == 1);
    REQUIRE(scan.descriptors.front().set == 0);
    REQUIRE(scan.descriptors.front().binding == 2);
    REQUIRE(scan.descriptors.front().descriptor_type ==
            VK_DESCRIPTOR_TYPE_STORAGE_BUFFER);
    REQUIRE(scan.descriptors.front().stages == VK_SHADER_STAGE_COMPUTE_BIT);
}
