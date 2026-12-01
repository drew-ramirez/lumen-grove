#include "app/Application.hpp"

#include "app/Time.hpp"
#include "assets/AssetManager.hpp"
#include "assets/AssetPaths.hpp"
#include "assets/GltfLoader.hpp"
#include "core/Logger.hpp"
#include "core/PathText.hpp"
#include "platform/Window.hpp"
#include "render/Renderer.hpp"

#include <charconv>
#include <cstdint>
#include <filesystem>
#include <stdexcept>
#include <string>
#include <string_view>
#include <system_error>

namespace lg {
namespace {

std::uint32_t parse_u32_option(std::string_view value, std::string_view option)
{
    std::uint32_t parsed = 0;
    const auto* first = value.data();
    const auto* last = first + value.size();
    const auto result = std::from_chars(first, last, parsed);
    if (result.ec != std::errc{} || result.ptr != last) {
        throw std::invalid_argument(std::string{option} +
                                    " expects an unsigned integer.");
    }
    return parsed;
}

void require_existing_file(const std::filesystem::path& path,
                           std::string_view label)
{
    if (!std::filesystem::is_regular_file(path)) {
        throw std::runtime_error("Smoke check failed: missing " +
                                 std::string{label} + " at " + path_utf8(path));
    }
}

} // namespace

ApplicationConfig parse_arguments(std::span<const char* const> args)
{
    ApplicationConfig config{};
    bool playable_room = false;

    for (std::size_t index = 1; index < args.size(); ++index) {
        const std::string_view arg{args[index]};
        if (arg == "--smoke") {
            config.smoke = true;
        } else if (arg == "--playable-room") {
            playable_room = true;
        } else if (arg == "--validation") {
            config.validation_enabled = true;
        } else if (arg == "--no-validation") {
            config.validation_enabled = false;
            config.validation_options.synchronization = false;
            config.validation_options.gpu_assisted = false;
        } else if (arg == "--sync-validation") {
            config.validation_enabled = true;
            config.validation_options.synchronization = true;
        } else if (arg == "--gpu-assisted-validation") {
            config.validation_enabled = true;
            config.validation_options.gpu_assisted = true;
        } else if (arg == "--check-memory-leaks") {
            config.validation_options.check_memory_leaks = true;
        } else if (arg == "--frames") {
            if (index + 1 >= args.size()) {
                throw std::invalid_argument("--frames requires a value.");
            }
            ++index;
            config.max_frames = parse_u32_option(args[index], "--frames");
        } else if (arg == "--shadow-resolution") {
            if (index + 1 >= args.size()) {
                throw std::invalid_argument(
                    "--shadow-resolution requires a value.");
            }
            ++index;
            config.shadow_resolution = render::clamp_shadow_resolution(
                parse_u32_option(args[index], "--shadow-resolution"));
        } else if (arg == "--gltf" || arg == "--scene") {
            if (index + 1 >= args.size() ||
                std::string_view{args[index + 1]}.empty() ||
                std::string_view{args[index + 1]}.starts_with("--")) {
                throw std::invalid_argument(std::string{arg} +
                                            " requires a path.");
            }
            auto& scene_path =
                arg == "--gltf" ? config.gltf_scene_path : config.scene_path;
            scene_path = std::filesystem::path{args[++index]};
        } else if (arg == "--spacetime") {
            if (index + 1 >= args.size()) {
                throw std::invalid_argument("--spacetime requires a value.");
            }
            config.spacetime_mode =
                spacetime::parse_spacetime_demo_mode(args[++index]);
        } else {
            throw std::invalid_argument("Unknown command-line option: " +
                                        std::string{arg});
        }
    }

    if (playable_room && (config.gltf_scene_path || config.scene_path)) {
        throw std::invalid_argument(
            "--playable-room cannot be combined with --gltf or --scene.");
    }
    if (config.gltf_scene_path && config.scene_path) {
        throw std::invalid_argument(
            "--gltf and --scene are mutually exclusive.");
    }
    if (playable_room) {
        config.scene_path = assets::playable_room_path();
    }
    return config;
}

Application::Application(ApplicationConfig config) : config_{config} {}

int Application::run(vk::ValidationReport* report)
{
    initialize_logger();
    if (report != nullptr) {
        report->rendered_frames = 0;
    }
    log().info("Lumen Grove starting ({})",
#if defined(NDEBUG)
               "Release"
#else
               "Debug"
#endif
    );

    if (config_.smoke) {
        require_existing_file(assets::asset_path("textures/checker.ppm"),
                              "checker texture");
        require_existing_file(assets::asset_path("models/simple_pyramid.obj"),
                              "simple OBJ model");
        require_existing_file(
            assets::asset_path("models/gltf/boombox/BoomBox.gltf"),
            "material viewer glTF model");
        require_existing_file(
            assets::asset_path("models/gltf/boombox/BoomBox.bin"),
            "material viewer glTF buffer");
        require_existing_file(
            assets::asset_path("textures/material_viewer/boombox/"
                               "BoomBox_baseColor.png"),
            "material viewer base color texture");
        require_existing_file(
            assets::asset_path("textures/material_viewer/boombox/"
                               "BoomBox_normal.png"),
            "material viewer normal texture");
        require_existing_file(assets::shader_path("raster/textured.vert.spv"),
                              "textured vertex shader");
        require_existing_file(assets::shader_path("raster/textured.frag.spv"),
                              "textured fragment shader");
        require_existing_file(
            assets::shader_path("raster/shadow_depth.vert.spv"),
            "shadow depth vertex shader");
        require_existing_file(assets::shader_path("raster/skybox.vert.spv"),
                              "skybox vertex shader");
        require_existing_file(assets::shader_path("raster/skybox.frag.spv"),
                              "skybox fragment shader");
        require_existing_file(assets::shader_path("post/fullscreen.vert.spv"),
                              "fullscreen post vertex shader");
        require_existing_file(assets::shader_path("post/tonemap.frag.spv"),
                              "tone map fragment shader");
        require_existing_file(
            assets::shader_path("post/bright_extract.frag.spv"),
            "bright extract fragment shader");
        require_existing_file(assets::shader_path("post/blur.frag.spv"),
                              "bloom blur fragment shader");
        require_existing_file(
            assets::shader_path("compute/first_image.comp.spv"),
            "first compute image shader");
        if (spacetime::is_spacetime_enabled(config_.spacetime_mode)) {
            require_existing_file(
                assets::shader_path("spacetime/showcase.comp.spv"),
                "spacetime compute shader");
            require_existing_file(
                assets::data_path("renderer_presets/spacetime_blackhole.json"),
                "spacetime preset");
            require_existing_file(
                assets::spacetime_data_path("showcase_geodesic_lut.txt"),
                "spacetime geodesic lookup table");
            require_existing_file(
                assets::asset_path(
                    "source/nasa/TychoSkymapII.t5_08192x04096.jpg"),
                "spacetime star map");
        }
        if (config_.scene_path) {
            assets::validate_scene_file_assets(*config_.scene_path, {});
            log().info("Smoke validated authored scene '{}'.",
                       path_utf8(*config_.scene_path));
        } else if (config_.gltf_scene_path) {
            require_existing_file(*config_.gltf_scene_path, "glTF scene");
            const auto scene =
                assets::load_gltf_scene(*config_.gltf_scene_path);
            log().info("Smoke glTF parse loaded {} primitive(s), {} "
                       "material(s), and {} texture reference(s).",
                       scene.primitives.size(),
                       scene.materials.size(),
                       scene.textures.size());
        }
        log().info(
            "Smoke startup validation completed without creating a window.");
        log().info("Lumen Grove shutdown");
        return 0;
    }

    Window window{WindowConfig{
        .width = config_.width,
        .height = config_.height,
        .title = std::string{config_.title},
    }};
    Renderer renderer{
        window,
        RendererConfig{
            .enable_validation = config_.validation_enabled,
            .validation_options = config_.validation_options,
            .validation_report = report,
            .shadow_resolution = config_.shadow_resolution,
            .gltf_scene_path = config_.gltf_scene_path,
            .scene_path = config_.scene_path,
            .spacetime_mode = config_.spacetime_mode,
            .playground_ui = config_.playground_ui,
            .scene_workspace =
                !config_.playground_ui && !config_.scene_path &&
                !config_.gltf_scene_path &&
                !spacetime::is_spacetime_enabled(config_.spacetime_mode),
        }};
    FrameTimer timer{};
    FixedStepClock simulation_clock{};

    std::uint32_t rendered_frames = 0;
    while (!window.should_close()) {
        if (config_.max_frames && rendered_frames >= *config_.max_frames) {
            break;
        }

        window.poll_events();
        if (window.input().key_pressed(Key::escape) &&
            !renderer.handle_workspace_escape()) {
            window.request_close();
        }
        if (window.should_close()) {
            break;
        }
        if (window.is_minimized()) {
            renderer.wait_idle();
            window.wait_events();
            timer.reset_delta();
            continue;
        }

        if (renderer.process_workspace_action()) {
            timer.reset_delta();
            (void)window.input().latch_tick();
        }
        const auto frame_time = timer.tick();
        const auto simulation =
            simulation_clock.advance(frame_time.delta_seconds);
        for (std::uint32_t step = 0; step < simulation.steps; ++step) {
            renderer.fixed_update(FixedStepClock::timestep_seconds,
                                  window.input().latch_tick());
        }
        if (renderer.process_scene_transition()) {
            timer.reset_delta();
        }
        if (renderer.draw_frame(frame_time.delta_seconds,
                                simulation.elapsed_seconds,
                                simulation.interpolation_alpha)) {
            ++rendered_frames;
        }
    }

    renderer.wait_idle();
    if (report != nullptr) {
        report->rendered_frames = rendered_frames;
    }
    log().info("Lumen Grove shutdown after {} rendered frame(s)",
               rendered_frames);
    return 0;
}

} // namespace lg
