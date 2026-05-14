#include "render/RenderGraph.hpp"

#include <catch2/catch_test_macros.hpp>

namespace {

[[nodiscard]] VkImage fake_image(std::uint64_t value)
{
    return reinterpret_cast<VkImage>(value);
}

} // namespace

TEST_CASE("Render graph compiles color write to sampled read barrier",
          "[render][graph]")
{
    lg::render::RenderGraph graph{};
    const auto color = graph.add_image("hdr",
                                       fake_image(1),
                                       VK_IMAGE_ASPECT_COLOR_BIT,
                                       VK_IMAGE_LAYOUT_UNDEFINED);
    const auto write = graph.add_pass("mesh");
    graph.use_image(
        write, color, lg::render::AccessKind::color_attachment_write);
    const auto read = graph.add_pass("tone map");
    graph.use_image(read, color, lg::render::AccessKind::sampled_read);

    const auto compiled = graph.compile();

    REQUIRE(compiled.barriers.size() == 2);
    REQUIRE(compiled.barriers[1].producer_pass == "mesh");
    REQUIRE(compiled.barriers[1].consumer_pass == "tone map");
    REQUIRE(compiled.barriers[1].old_layout ==
            VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL);
    REQUIRE(compiled.barriers[1].new_layout ==
            VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
}

TEST_CASE("Render graph compiles depth write to sampled read barrier",
          "[render][graph]")
{
    lg::render::RenderGraph graph{};
    const auto depth = graph.add_image("shadow",
                                       fake_image(2),
                                       VK_IMAGE_ASPECT_DEPTH_BIT,
                                       VK_IMAGE_LAYOUT_UNDEFINED);
    const auto shadow = graph.add_pass("shadow");
    graph.use_image(
        shadow, depth, lg::render::AccessKind::depth_attachment_write);
    const auto mesh = graph.add_pass("mesh");
    graph.use_image(mesh, depth, lg::render::AccessKind::sampled_read);

    const auto compiled = graph.compile();

    REQUIRE(compiled.barriers.size() == 2);
    REQUIRE(compiled.barriers[1].old_layout ==
            VK_IMAGE_LAYOUT_DEPTH_ATTACHMENT_OPTIMAL);
    REQUIRE(compiled.barriers[1].new_layout ==
            VK_IMAGE_LAYOUT_DEPTH_STENCIL_READ_ONLY_OPTIMAL);
}

TEST_CASE("Render graph compiles bloom ping-pong barriers", "[render][graph]")
{
    lg::render::RenderGraph graph{};
    const auto extract = graph.add_image("bloom extract",
                                         fake_image(3),
                                         VK_IMAGE_ASPECT_COLOR_BIT,
                                         VK_IMAGE_LAYOUT_UNDEFINED);
    const auto blur = graph.add_image("bloom blur",
                                      fake_image(4),
                                      VK_IMAGE_ASPECT_COLOR_BIT,
                                      VK_IMAGE_LAYOUT_UNDEFINED);
    const auto extract_pass = graph.add_pass("bloom extract");
    graph.use_image(
        extract_pass, extract, lg::render::AccessKind::color_attachment_write);
    const auto blur_x = graph.add_pass("bloom blur x");
    graph.use_image(blur_x, extract, lg::render::AccessKind::sampled_read);
    graph.use_image(
        blur_x, blur, lg::render::AccessKind::color_attachment_write);
    const auto blur_y = graph.add_pass("bloom blur y");
    graph.use_image(blur_y, blur, lg::render::AccessKind::sampled_read);
    graph.use_image(
        blur_y, extract, lg::render::AccessKind::color_attachment_write);

    const auto compiled = graph.compile();

    REQUIRE(compiled.barriers.size() == 5);
    REQUIRE(compiled.barriers_for_pass("bloom blur x").size() == 2);
    REQUIRE(compiled.barriers_for_pass("bloom blur y").size() == 2);
}

TEST_CASE("Render graph compiles swapchain write to present barrier",
          "[render][graph]")
{
    lg::render::RenderGraph graph{};
    const auto swapchain = graph.add_image("swapchain",
                                           fake_image(5),
                                           VK_IMAGE_ASPECT_COLOR_BIT,
                                           VK_IMAGE_LAYOUT_UNDEFINED);
    const auto tone = graph.add_pass("tone map");
    graph.use_image(
        tone, swapchain, lg::render::AccessKind::color_attachment_write);
    const auto present = graph.add_pass("present");
    graph.use_image(present, swapchain, lg::render::AccessKind::present);

    const auto compiled = graph.compile();

    REQUIRE(compiled.barriers.size() == 2);
    REQUIRE(compiled.barriers[1].old_layout ==
            VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL);
    REQUIRE(compiled.barriers[1].new_layout == VK_IMAGE_LAYOUT_PRESENT_SRC_KHR);
}
