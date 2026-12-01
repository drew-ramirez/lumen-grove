#include "render/RenderGraph.hpp"

#include <catch2/catch_test_macros.hpp>

#include <string>

namespace {

[[nodiscard]] VkImage fake_image(std::uint64_t value)
{
    return reinterpret_cast<VkImage>(value);
}

[[nodiscard]] VkBuffer fake_buffer(std::uint64_t value)
{
    return reinterpret_cast<VkBuffer>(value);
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

TEST_CASE("Render graph compiles color write to compute sampled read barrier",
          "[render][graph][spacetime]")
{
    lg::render::RenderGraph graph{};
    const auto color = graph.add_image("spacetime_source",
                                       fake_image(9),
                                       VK_IMAGE_ASPECT_COLOR_BIT,
                                       VK_IMAGE_LAYOUT_UNDEFINED);
    const auto mesh = graph.add_pass("Mesh Pass");
    graph.use_image(
        mesh, color, lg::render::AccessKind::color_attachment_write);
    const auto spacetime = graph.add_pass("Spacetime Pass");
    graph.use_image(
        spacetime, color, lg::render::AccessKind::compute_sampled_read);

    const auto compiled = graph.compile();

    REQUIRE(compiled.barriers.size() == 2);
    REQUIRE(compiled.barriers[1].producer_pass == "Mesh Pass");
    REQUIRE(compiled.barriers[1].consumer_pass == "Spacetime Pass");
    REQUIRE(compiled.barriers[1].old_layout ==
            VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL);
    REQUIRE(compiled.barriers[1].new_layout ==
            VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
    REQUIRE(compiled.barriers[1].src_stage ==
            VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT);
    REQUIRE(compiled.barriers[1].dst_stage ==
            VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT);
    REQUIRE(compiled.barriers[1].dst_access ==
            VK_ACCESS_2_SHADER_SAMPLED_READ_BIT);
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

TEST_CASE("Render graph orders depth reuse when discarding old contents",
          "[render][graph]")
{
    lg::render::RenderGraph graph{};
    const auto depth =
        graph.add_image("scene depth",
                        fake_image(2),
                        VK_IMAGE_ASPECT_DEPTH_BIT,
                        VK_IMAGE_LAYOUT_UNDEFINED,
                        lg::render::AccessKind::depth_attachment_write);
    const auto mesh = graph.add_pass("mesh");
    graph.use_image(
        mesh, depth, lg::render::AccessKind::depth_attachment_write);

    const auto compiled = graph.compile();
    constexpr auto depth_stages = VK_PIPELINE_STAGE_2_EARLY_FRAGMENT_TESTS_BIT |
                                  VK_PIPELINE_STAGE_2_LATE_FRAGMENT_TESTS_BIT;

    REQUIRE(compiled.barriers.size() == 1);
    const auto& barrier = compiled.barriers.at(0);
    REQUIRE(barrier.old_layout == VK_IMAGE_LAYOUT_UNDEFINED);
    REQUIRE(barrier.new_layout == VK_IMAGE_LAYOUT_DEPTH_ATTACHMENT_OPTIMAL);
    REQUIRE(barrier.src_stage == depth_stages);
    REQUIRE(barrier.src_access ==
            VK_ACCESS_2_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT);
    REQUIRE(barrier.dst_stage == depth_stages);
    REQUIRE(barrier.dst_access ==
            VK_ACCESS_2_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT);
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
                                           VK_IMAGE_LAYOUT_UNDEFINED,
                                           lg::render::AccessKind::present);
    const auto tone = graph.add_pass("tone map");
    graph.use_image(
        tone, swapchain, lg::render::AccessKind::color_attachment_write);
    const auto present = graph.add_pass("present");
    graph.use_image(present, swapchain, lg::render::AccessKind::present);

    const auto compiled = graph.compile();

    REQUIRE(compiled.barriers.size() == 2);
    const auto& acquire_barrier = compiled.barriers.at(0);
    const auto& present_barrier = compiled.barriers.at(1);
    REQUIRE(acquire_barrier.src_stage ==
            VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT);
    REQUIRE(acquire_barrier.src_access == VK_ACCESS_2_NONE);
    REQUIRE(acquire_barrier.dst_stage ==
            VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT);
    REQUIRE(acquire_barrier.dst_access ==
            VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT);
    REQUIRE(present_barrier.old_layout ==
            VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL);
    REQUIRE(present_barrier.new_layout == VK_IMAGE_LAYOUT_PRESENT_SRC_KHR);
    REQUIRE(present_barrier.dst_stage ==
            VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT);
    REQUIRE(present_barrier.dst_access == VK_ACCESS_2_NONE);
}

TEST_CASE(
    "Render graph compiles compute write to fragment storage read barrier",
    "[render][graph]")
{
    lg::render::RenderGraph graph{};
    const auto tile_headers =
        graph.add_buffer("forward_plus_tile_headers", fake_buffer(6), 4096);
    const auto cull = graph.add_pass("Forward+ Light Cull");
    graph.use_buffer(
        cull, tile_headers, lg::render::AccessKind::storage_buffer_write);
    const auto shade = graph.add_pass("Forward+ Shade");
    graph.use_buffer(
        shade, tile_headers, lg::render::AccessKind::storage_buffer_read);

    const auto compiled = graph.compile();

    REQUIRE(compiled.buffer_barriers.size() == 1);
    REQUIRE(compiled.buffer_barriers[0].producer_pass == "Forward+ Light Cull");
    REQUIRE(compiled.buffer_barriers[0].consumer_pass == "Forward+ Shade");
    REQUIRE(compiled.buffer_barriers[0].src_stage ==
            VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT);
    REQUIRE(compiled.buffer_barriers[0].dst_stage ==
            VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT);
    REQUIRE(compiled.debug_dump().find("buffer barrier "
                                       "forward_plus_tile_headers") !=
            std::string::npos);
}

TEST_CASE("Render graph compiles compute write to vertex storage read barrier",
          "[render][graph][compute][particle-render]")
{
    lg::render::RenderGraph graph{};
    const auto particles =
        graph.add_buffer("gpu_particles", fake_buffer(7), 48U * 1024U);
    const auto update = graph.add_pass("GPU Particle Update");
    graph.use_buffer(
        update, particles, lg::render::AccessKind::storage_buffer_write);
    const auto render = graph.add_pass("GPU Particle Render");
    graph.use_buffer(
        render, particles, lg::render::AccessKind::vertex_storage_buffer_read);

    const auto compiled = graph.compile();

    REQUIRE(compiled.buffer_barriers.size() == 1);
    REQUIRE(compiled.buffer_barriers[0].producer_pass == "GPU Particle Update");
    REQUIRE(compiled.buffer_barriers[0].consumer_pass == "GPU Particle Render");
    REQUIRE(compiled.buffer_barriers[0].src_stage ==
            VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT);
    REQUIRE(compiled.buffer_barriers[0].dst_stage ==
            VK_PIPELINE_STAGE_2_VERTEX_SHADER_BIT);
    REQUIRE(compiled.buffer_barriers[0].dst_access ==
            VK_ACCESS_2_SHADER_STORAGE_READ_BIT);
}

TEST_CASE("Render graph compiles compute storage image to sampled read barrier",
          "[render][graph][compute]")
{
    lg::render::RenderGraph graph{};
    const auto output = graph.add_image("compute_output",
                                        fake_image(7),
                                        VK_IMAGE_ASPECT_COLOR_BIT,
                                        VK_IMAGE_LAYOUT_UNDEFINED);
    const auto compute = graph.add_pass("Compute Image");
    graph.use_image(
        compute, output, lg::render::AccessKind::storage_image_write);
    const auto display = graph.add_pass("Fullscreen Display");
    graph.use_image(display, output, lg::render::AccessKind::sampled_read);

    const auto compiled = graph.compile();

    REQUIRE(compiled.barriers.size() == 2);
    REQUIRE(compiled.barriers[0].producer_pass == "external");
    REQUIRE(compiled.barriers[0].consumer_pass == "Compute Image");
    REQUIRE(compiled.barriers[0].new_layout == VK_IMAGE_LAYOUT_GENERAL);
    REQUIRE(compiled.barriers[0].dst_stage ==
            VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT);
    REQUIRE(compiled.barriers[0].dst_access ==
            VK_ACCESS_2_SHADER_STORAGE_WRITE_BIT);
    REQUIRE(compiled.barriers[1].producer_pass == "Compute Image");
    REQUIRE(compiled.barriers[1].consumer_pass == "Fullscreen Display");
    REQUIRE(compiled.barriers[1].old_layout == VK_IMAGE_LAYOUT_GENERAL);
    REQUIRE(compiled.barriers[1].new_layout ==
            VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
    REQUIRE(compiled.barriers[1].src_access ==
            VK_ACCESS_2_SHADER_STORAGE_WRITE_BIT);
    REQUIRE(compiled.barriers[1].dst_access ==
            VK_ACCESS_2_SHADER_SAMPLED_READ_BIT);
}

TEST_CASE(
    "Render graph preserves storage image write hazards in general layout",
    "[render][graph][compute]")
{
    lg::render::RenderGraph graph{};
    const auto output = graph.add_image("compute_ping_pong",
                                        fake_image(8),
                                        VK_IMAGE_ASPECT_COLOR_BIT,
                                        VK_IMAGE_LAYOUT_GENERAL);
    const auto first = graph.add_pass("First Compute");
    graph.use_image(first, output, lg::render::AccessKind::storage_image_write);
    const auto second = graph.add_pass("Second Compute");
    graph.use_image(
        second, output, lg::render::AccessKind::storage_image_write);

    const auto compiled = graph.compile();

    REQUIRE(compiled.barriers.size() == 1);
    REQUIRE(compiled.barriers[0].producer_pass == "First Compute");
    REQUIRE(compiled.barriers[0].consumer_pass == "Second Compute");
    REQUIRE(compiled.barriers[0].old_layout == VK_IMAGE_LAYOUT_GENERAL);
    REQUIRE(compiled.barriers[0].new_layout == VK_IMAGE_LAYOUT_GENERAL);
    REQUIRE(compiled.barriers[0].src_access ==
            VK_ACCESS_2_SHADER_STORAGE_WRITE_BIT);
    REQUIRE(compiled.barriers[0].dst_access ==
            VK_ACCESS_2_SHADER_STORAGE_WRITE_BIT);
}

TEST_CASE("Render graph orders attachment loads after same-layout writes",
          "[render][graph]")
{
    using lg::render::AccessKind;
    lg::render::RenderGraph graph{};
    const auto color =
        graph.add_image("color",
                        fake_image(1),
                        VK_IMAGE_ASPECT_COLOR_BIT,
                        VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL);
    const auto clear = graph.add_pass("clear");
    graph.use_image(clear, color, AccessKind::color_attachment_write);
    const auto overlay = graph.add_pass("overlay");
    graph.use_image(overlay, color, AccessKind::color_attachment_read_write);

    const auto compiled = graph.compile();
    const auto barriers = compiled.barriers_for_pass("overlay");

    REQUIRE(barriers.size() == 1);
    CHECK(barriers.front().old_layout ==
          VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL);
    CHECK(barriers.front().new_layout == barriers.front().old_layout);
    CHECK(barriers.front().src_access ==
          VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT);
    CHECK(barriers.front().dst_access ==
          (VK_ACCESS_2_COLOR_ATTACHMENT_READ_BIT |
           VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT));
}

TEST_CASE("Render graph orders same-layout storage image reads and writes",
          "[render][graph][compute]")
{
    using lg::render::AccessKind;
    lg::render::RenderGraph graph{};
    const auto image = graph.add_image("storage",
                                       fake_image(1),
                                       VK_IMAGE_ASPECT_COLOR_BIT,
                                       VK_IMAGE_LAYOUT_GENERAL);
    const auto seed = graph.add_pass("seed");
    graph.use_image(seed, image, AccessKind::storage_image_write);
    const auto read = graph.add_pass("read");
    graph.use_image(read, image, AccessKind::storage_image_read);
    const auto overwrite = graph.add_pass("overwrite");
    graph.use_image(overwrite, image, AccessKind::storage_image_write);

    const auto compiled = graph.compile();
    const auto raw = compiled.barriers_for_pass("read");
    const auto war = compiled.barriers_for_pass("overwrite");

    REQUIRE(raw.size() == 1);
    REQUIRE(war.size() == 1);
    CHECK(raw.front().old_layout == raw.front().new_layout);
    CHECK(raw.front().src_access == VK_ACCESS_2_SHADER_STORAGE_WRITE_BIT);
    CHECK(raw.front().dst_access == VK_ACCESS_2_SHADER_STORAGE_READ_BIT);
    CHECK(war.front().old_layout == war.front().new_layout);
    CHECK(war.front().src_stage == VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT);
    CHECK(war.front().src_access == VK_ACCESS_2_SHADER_STORAGE_READ_BIT);
    CHECK(war.front().dst_access == VK_ACCESS_2_SHADER_STORAGE_WRITE_BIT);
}

TEST_CASE("Render graph joins vertex and compute image readers",
          "[render][graph]")
{
    using lg::render::AccessKind;
    lg::render::RenderGraph graph{};
    const auto image = graph.add_image("read across shader stages",
                                       fake_image(1),
                                       VK_IMAGE_ASPECT_COLOR_BIT,
                                       VK_IMAGE_LAYOUT_GENERAL);
    const auto write = graph.add_pass("write");
    graph.use_image(write, image, AccessKind::storage_image_write);
    const auto vertex = graph.add_pass("vertex sample");
    graph.use_image(vertex,
                    image,
                    AccessKind::sampled_read,
                    VK_PIPELINE_STAGE_2_VERTEX_SHADER_BIT);
    const auto compute = graph.add_pass("compute sample");
    graph.use_image(compute,
                    image,
                    AccessKind::sampled_read,
                    VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT);
    const auto overwrite = graph.add_pass("overwrite");
    graph.use_image(overwrite, image, AccessKind::storage_image_write);

    const auto compiled = graph.compile();
    const auto read = compiled.barriers_for_pass("vertex sample");
    const auto after_reads = compiled.barriers_for_pass("overwrite");
    constexpr auto reader_stages = VK_PIPELINE_STAGE_2_VERTEX_SHADER_BIT |
                                   VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT;

    REQUIRE(read.size() == 1);
    REQUIRE(after_reads.size() == 1);
    CHECK(compiled.barriers_for_pass("compute sample").empty());
    CHECK(read.front().dst_stage == reader_stages);
    CHECK(read.front().dst_access == VK_ACCESS_2_SHADER_SAMPLED_READ_BIT);
    CHECK(after_reads.front().src_stage == reader_stages);
    CHECK(after_reads.front().src_access ==
          VK_ACCESS_2_SHADER_SAMPLED_READ_BIT);
}

TEST_CASE(
    "Render graph joins buffer readers between transfer and compute writes",
    "[render][graph]")
{
    using lg::render::AccessKind;
    lg::render::RenderGraph graph{};
    const auto buffer = graph.add_buffer("data", fake_buffer(1), 4096);
    const auto copy = graph.add_pass("copy");
    graph.use_buffer(copy, buffer, AccessKind::transfer_buffer_write);
    const auto vertex = graph.add_pass("vertex read");
    graph.use_buffer(vertex, buffer, AccessKind::vertex_storage_buffer_read);
    const auto fragment = graph.add_pass("fragment read");
    graph.use_buffer(fragment, buffer, AccessKind::storage_buffer_read);
    const auto update = graph.add_pass("update");
    graph.use_buffer(update, buffer, AccessKind::storage_buffer_read_write);

    const auto compiled = graph.compile();
    const auto read = compiled.buffer_barriers_for_pass("vertex read");
    const auto write = compiled.buffer_barriers_for_pass("update");
    constexpr auto reader_stages = VK_PIPELINE_STAGE_2_VERTEX_SHADER_BIT |
                                   VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT;

    REQUIRE(read.size() == 1);
    REQUIRE(write.size() == 1);
    CHECK(compiled.buffer_barriers_for_pass("fragment read").empty());
    CHECK(read.front().src_stage == VK_PIPELINE_STAGE_2_COPY_BIT);
    CHECK(read.front().src_access == VK_ACCESS_2_TRANSFER_WRITE_BIT);
    CHECK(read.front().dst_stage == reader_stages);
    CHECK(write.front().src_stage == reader_stages);
    CHECK(write.front().dst_access == (VK_ACCESS_2_SHADER_STORAGE_READ_BIT |
                                       VK_ACCESS_2_SHADER_STORAGE_WRITE_BIT));
}

TEST_CASE("Render graph rejects duplicate resource declarations in a pass",
          "[render][graph]")
{
    using lg::render::AccessKind;
    lg::render::RenderGraph graph{};
    const auto color = graph.add_image("color",
                                       fake_image(1),
                                       VK_IMAGE_ASPECT_COLOR_BIT,
                                       VK_IMAGE_LAYOUT_UNDEFINED);
    const auto buffer = graph.add_buffer("data", fake_buffer(1), 4096);
    const auto pass = graph.add_pass("draw");
    graph.use_image(pass, color, AccessKind::color_attachment_read_write);
    graph.use_buffer(pass, buffer, AccessKind::storage_buffer_read_write);

    CHECK_THROWS(graph.use_image(pass, color, AccessKind::sampled_read));
    CHECK_THROWS(
        graph.use_buffer(pass, buffer, AccessKind::storage_buffer_read));
}

TEST_CASE("Render graph merges adjacent subresources with equal dependencies",
          "[render][graph]")
{
    using lg::render::AccessKind;
    using lg::render::RenderGraph;
    RenderGraph graph{};
    const auto image = graph.add_image("array image",
                                       fake_image(1),
                                       VK_IMAGE_ASPECT_COLOR_BIT,
                                       VK_IMAGE_LAYOUT_UNDEFINED,
                                       std::nullopt,
                                       {.mip_levels = 3, .array_layers = 4});
    const auto pass = graph.add_pass("sample texture");
    graph.use_image(pass,
                    image,
                    AccessKind::sampled_read,
                    VK_PIPELINE_STAGE_2_NONE,
                    {.base_mip_level = 1, .base_array_layer = 1});

    const auto compiled = graph.compile();
    const auto barriers = compiled.barriers_for_pass("sample texture");
    REQUIRE(barriers.size() == 1);
    CHECK(barriers.front().range.aspectMask == VK_IMAGE_ASPECT_COLOR_BIT);
    CHECK(barriers.front().range.baseMipLevel == 1);
    CHECK(barriers.front().range.levelCount == 2);
    CHECK(barriers.front().range.baseArrayLayer == 1);
    CHECK(barriers.front().range.layerCount == 3);
}

TEST_CASE("Render graph tracks mip and layer layouts across submissions",
          "[render][graph]")
{
    using lg::render::AccessKind;
    using lg::render::ImageSubresourceSize;
    using lg::render::RenderGraph;
    const auto texture = fake_image(1);
    constexpr ImageSubresourceSize size{.mip_levels = 2, .array_layers = 2};
    RenderGraph first{};
    const auto image = first.add_image("texture",
                                       texture,
                                       VK_IMAGE_ASPECT_COLOR_BIT,
                                       VK_IMAGE_LAYOUT_UNDEFINED,
                                       std::nullopt,
                                       size);
    const auto init = first.add_pass("Initialize texture");
    first.use_image(init,
                    image,
                    AccessKind::storage_image_write,
                    VK_PIPELINE_STAGE_2_NONE,
                    {.level_count = 1});
    first.use_image(init,
                    image,
                    AccessKind::color_attachment_write,
                    VK_PIPELINE_STAGE_2_NONE,
                    {.base_mip_level = 1, .base_array_layer = 1});
    CHECK_THROWS(first.use_image(init, image, AccessKind::sampled_read));
    CHECK_THROWS(first.use_image(init,
                                 image,
                                 AccessKind::sampled_read,
                                 VK_PIPELINE_STAGE_2_NONE,
                                 {.base_mip_level = 1, .level_count = 2}));

    const auto submitted = first.compile();
    RenderGraph next{};
    const auto persisted = next.add_image("texture",
                                          texture,
                                          VK_IMAGE_ASPECT_COLOR_BIT,
                                          VK_IMAGE_LAYOUT_UNDEFINED,
                                          std::nullopt,
                                          size);
    const auto sample = next.add_pass("Sample texture");
    next.use_image(sample, persisted, AccessKind::sampled_read);

    const auto compiled = next.compile(submitted.final_image_states);
    const auto barriers = compiled.barriers_for_pass("Sample texture");
    REQUIRE(barriers.size() == 3);
    CHECK(barriers[0].old_layout == VK_IMAGE_LAYOUT_GENERAL);
    CHECK(barriers[0].src_stage == VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT);
    CHECK(barriers[0].src_access == VK_ACCESS_2_SHADER_STORAGE_WRITE_BIT);
    CHECK(barriers[0].range.baseMipLevel == 0);
    CHECK(barriers[0].range.layerCount == 2);
    CHECK(barriers[1].old_layout == VK_IMAGE_LAYOUT_UNDEFINED);
    CHECK(barriers[1].range.baseMipLevel == 1);
    CHECK(barriers[1].range.baseArrayLayer == 0);
    CHECK(barriers[2].old_layout == VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL);
    CHECK(barriers[2].src_access == VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT);
    CHECK(barriers[2].range.baseMipLevel == 1);
    CHECK(barriers[2].range.baseArrayLayer == 1);
}

TEST_CASE("Render graph preserves unused swapchain image state until forgotten",
          "[render][graph]")
{
    using lg::render::AccessKind;
    using lg::render::RenderGraph;
    using lg::render::RenderGraphImageStates;
    const auto record = [](VkImage image,
                           const RenderGraphImageStates& previous) {
        RenderGraph graph{};
        const auto resource = graph.add_image("swapchain",
                                              image,
                                              VK_IMAGE_ASPECT_COLOR_BIT,
                                              VK_IMAGE_LAYOUT_UNDEFINED,
                                              AccessKind::present);
        const auto draw = graph.add_pass("draw");
        graph.use_image(draw, resource, AccessKind::color_attachment_write);
        const auto present = graph.add_pass("present");
        graph.use_image(present, resource, AccessKind::present);
        return graph.compile(previous);
    };
    const auto first_image = fake_image(1);
    const auto second_image = fake_image(2);
    const auto first = record(first_image, {});
    const auto second = record(second_image, first.final_image_states);
    auto third = record(first_image, second.final_image_states);
    const auto reused = third.barriers_for_pass("draw");
    REQUIRE(reused.size() == 1);
    CHECK(reused.front().old_layout == VK_IMAGE_LAYOUT_PRESENT_SRC_KHR);
    CHECK(reused.front().src_stage ==
          VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT);
    CHECK(reused.front().src_access == VK_ACCESS_2_NONE);

    third.final_image_states.forget(first_image);
    const auto recreated = record(first_image, third.final_image_states);
    const auto fresh = recreated.barriers_for_pass("draw");
    REQUIRE(fresh.size() == 1);
    CHECK(fresh.front().old_layout == VK_IMAGE_LAYOUT_UNDEFINED);
    CHECK(fresh.front().src_stage ==
          VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT);
}

TEST_CASE("Render graph extends persistent visibility to another reader stage",
          "[render][graph]")
{
    using lg::render::AccessKind;
    using lg::render::RenderGraph;
    const auto texture = fake_image(1);
    RenderGraph first{};
    const auto image = first.add_image("texture",
                                       texture,
                                       VK_IMAGE_ASPECT_COLOR_BIT,
                                       VK_IMAGE_LAYOUT_UNDEFINED);
    const auto write = first.add_pass("write");
    first.use_image(write, image, AccessKind::storage_image_write);
    const auto read = first.add_pass("vertex");
    first.use_image(read,
                    image,
                    AccessKind::sampled_read,
                    VK_PIPELINE_STAGE_2_VERTEX_SHADER_BIT);
    const auto submitted = first.compile();

    RenderGraph next{};
    const auto persisted = next.add_image("texture",
                                          texture,
                                          VK_IMAGE_ASPECT_COLOR_BIT,
                                          VK_IMAGE_LAYOUT_UNDEFINED);
    const auto sample = next.add_pass("fragment");
    next.use_image(sample, persisted, AccessKind::sampled_read);
    const auto compiled = next.compile(submitted.final_image_states);
    const auto barriers = compiled.barriers_for_pass("fragment");
    REQUIRE(barriers.size() == 1);
    CHECK(barriers.front().old_layout ==
          VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
    CHECK(barriers.front().new_layout == barriers.front().old_layout);
    CHECK((barriers.front().src_stage &
           VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT) != 0);
    CHECK((barriers.front().src_access &
           VK_ACCESS_2_SHADER_STORAGE_WRITE_BIT) != 0);
    CHECK(barriers.front().dst_stage ==
          VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT);
}

TEST_CASE("Render graph seeds imported buffer hazards across submissions",
          "[render][graph]")
{
    using lg::render::AccessKind;
    using lg::render::RenderGraph;
    constexpr auto initial_stages = VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT |
                                    VK_PIPELINE_STAGE_2_VERTEX_SHADER_BIT;
    RenderGraph graph{};
    const auto particles =
        graph.add_buffer("particles",
                         fake_buffer(1),
                         4096,
                         AccessKind::storage_buffer_read_write,
                         initial_stages);
    const auto update = graph.add_pass("update");
    graph.use_buffer(update, particles, AccessKind::storage_buffer_read_write);

    const auto compiled = graph.compile();
    const auto barriers = compiled.buffer_barriers_for_pass("update");
    REQUIRE(barriers.size() == 1);
    CHECK(barriers.front().src_stage == initial_stages);
    CHECK(barriers.front().src_access ==
          (VK_ACCESS_2_SHADER_STORAGE_READ_BIT |
           VK_ACCESS_2_SHADER_STORAGE_WRITE_BIT));
    CHECK(barriers.front().dst_stage == VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT);
}
