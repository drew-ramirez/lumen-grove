#include "assets/AssetPaths.hpp"
#include "passes/SpacetimePass.hpp"
#include "vk/ShaderInterface.hpp"
#include "vk/ShaderModule.hpp"

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <iterator>
#include <stdexcept>
#include <string>
#include <vector>

namespace {

[[nodiscard]] std::vector<std::uint32_t> shader_words(const char* path)
{
    return lg::vk::read_spirv_words(lg::assets::shader_path(path));
}

} // namespace

TEST_CASE("Shader interface reflects vertex inputs and push constants",
          "[vk][shader-interface]")
{
    const std::array modules{lg::vk::reflect_shader_interface(
        shader_words("raster/shadow_depth.vert.spv"))};
    const auto& reflection = modules.front();

    REQUIRE(reflection.stage == VK_SHADER_STAGE_VERTEX_BIT);
    REQUIRE(reflection.vertex_inputs.size() == 1);
    CHECK(reflection.vertex_inputs.front().location == 0);
    CHECK(reflection.vertex_inputs.front().format ==
          VK_FORMAT_R32G32B32_SFLOAT);
    REQUIRE(reflection.push_constants.size() == 1);
    CHECK(reflection.push_constants.front().offset == 0);
    CHECK(reflection.push_constants.front().size == 128);

    auto spec = lg::vk::make_shadow_shader_spec();
    REQUIRE(lg::vk::validate_shader_interface(spec, modules).empty());
    spec.vertex_inputs.front().format = VK_FORMAT_R32G32_SFLOAT;
    REQUIRE_FALSE(lg::vk::validate_shader_interface(spec, modules).empty());
}

TEST_CASE("Shader interface validator reports changed binding",
          "[vk][shader-interface]")
{
    const std::array modules{lg::vk::reflect_shader_interface(
        shader_words("compute/first_image.comp.spv"))};
    auto spec = lg::vk::make_compute_image_shader_spec();
    spec.descriptors.front().binding = 7;
    const auto diagnostics = lg::vk::validate_shader_interface(spec, modules);

    REQUIRE(std::ranges::any_of(diagnostics, [](const std::string& diagnostic) {
        return diagnostic.find("outImage") != std::string::npos &&
               diagnostic.find("0:7") != std::string::npos;
    }));
}

TEST_CASE("Shader interface reflects compute storage images and counts",
          "[vk][shader-interface][compute]")
{
    const std::array modules{lg::vk::reflect_shader_interface(
        shader_words("compute/first_image.comp.spv"))};
    const auto& reflection = modules.front();

    REQUIRE(reflection.stage == VK_SHADER_STAGE_COMPUTE_BIT);
    REQUIRE(reflection.descriptors.size() == 1);
    CHECK(reflection.descriptors.front().descriptor_type ==
          VK_DESCRIPTOR_TYPE_STORAGE_IMAGE);
    CHECK(reflection.descriptors.front().descriptor_count == 1);

    auto spec = lg::vk::make_compute_image_shader_spec();
    REQUIRE(lg::vk::validate_shader_interface(spec, modules).empty());
    spec.descriptors.front().descriptor_count = 2;
    REQUIRE_FALSE(lg::vk::validate_shader_interface(spec, modules).empty());
}

TEST_CASE("Spacetime shader interface requires LUTs and star map",
          "[vk][shader-interface][spacetime]")
{
    const std::array modules{lg::vk::reflect_shader_interface(
        shader_words("spacetime/showcase.comp.spv"))};
    const auto spec = lg::vk::make_spacetime_black_hole_shader_spec();
    const auto& reflection = modules.front();

    REQUIRE(lg::vk::validate_shader_interface(spec, modules).empty());
    REQUIRE(reflection.stage == VK_SHADER_STAGE_COMPUTE_BIT);
    REQUIRE(reflection.descriptors.size() == 7);
    REQUIRE(reflection.push_constants.size() == 1);
    CHECK(reflection.push_constants.front().size ==
          sizeof(lg::passes::SpacetimePushConstants));
    STATIC_REQUIRE(sizeof(lg::passes::SpacetimeFrameGpuData) % 16U == 0U);
    STATIC_REQUIRE(sizeof(lg::passes::SpacetimePushConstants) <= 128U);
}

TEST_CASE("Shader interface reflects compute storage buffers",
          "[vk][shader-interface][compute]")
{
    const auto reflection = lg::vk::reflect_shader_interface(
        shader_words("compute/particle_update.comp.spv"));

    REQUIRE(reflection.descriptors.size() == 1);
    const auto& descriptor = reflection.descriptors.front();
    CHECK(descriptor.set == 0);
    CHECK(descriptor.binding == 0);
    CHECK(descriptor.descriptor_type == VK_DESCRIPTOR_TYPE_STORAGE_BUFFER);
    CHECK(descriptor.descriptor_count == 1);
    CHECK(descriptor.stages == VK_SHADER_STAGE_COMPUTE_BIT);
}

TEST_CASE("Shader interface rejects a range that misses push constants",
          "[vk][shader-interface][compute]")
{
    const std::array modules{lg::vk::reflect_shader_interface(
        shader_words("compute/first_image.comp.spv"))};
    auto spec = lg::vk::make_compute_image_shader_spec();

    SECTION("Undersized range")
    {
        spec.push_constants.front().size = 12;
    }
    SECTION("Wrong offset")
    {
        spec.push_constants.front().offset = 4;
    }
    REQUIRE_FALSE(lg::vk::validate_shader_interface(spec, modules).empty());
}

TEST_CASE("Shader interface validates SPIR-V without debug names",
          "[vk][shader-interface]")
{
    const auto words = shader_words("compute/first_image.comp.spv");
    constexpr std::size_t header_size = 5;
    constexpr std::uint32_t op_name = 5;
    constexpr std::uint32_t op_member_name = 6;
    REQUIRE(words.size() > header_size);

    auto instruction =
        std::next(words.begin(), static_cast<std::ptrdiff_t>(header_size));
    std::vector stripped(words.begin(), instruction);
    while (instruction != words.end()) {
        const auto word_count =
            static_cast<std::ptrdiff_t>(*instruction >> 16U);
        const auto opcode = *instruction & 0xffffU;
        REQUIRE(word_count > 0);
        REQUIRE(word_count <= std::distance(instruction, words.end()));
        const auto next = std::next(instruction, word_count);
        if (opcode != op_name && opcode != op_member_name) {
            stripped.insert(stripped.end(), instruction, next);
        }
        instruction = next;
    }
    REQUIRE(stripped.size() < words.size());

    const std::array modules{lg::vk::reflect_shader_interface(stripped)};
    REQUIRE(lg::vk::validate_shader_interface(
                lg::vk::make_compute_image_shader_spec(), modules)
                .empty());
}

TEST_CASE("Shader interface rejects a corrupt SPIR-V header",
          "[vk][shader-interface]")
{
    auto words = shader_words("compute/first_image.comp.spv");
    REQUIRE_FALSE(words.empty());

    SECTION("Invalid magic")
    {
        words.front() = 0;
    }
    SECTION("Incomplete header")
    {
        words.resize(2);
    }

    REQUIRE_THROWS_AS(lg::vk::reflect_shader_interface(words),
                      std::runtime_error);
}
