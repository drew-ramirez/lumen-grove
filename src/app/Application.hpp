#pragma once

#include "render/ShadowConfig.hpp"
#include "spacetime/Spacetime.hpp"
#include "vk/Validation.hpp"

#include <cstdint>
#include <filesystem>
#include <optional>
#include <span>
#include <string_view>

namespace lg {

struct ApplicationConfig {
    std::uint32_t width{1280};
    std::uint32_t height{720};
    std::string_view title{"Lumen Grove"};
    bool smoke{false};
    bool validation_enabled{
#if defined(NDEBUG)
        false
#else
        true
#endif
    };
    vk::ValidationOptions validation_options{};
    std::optional<std::uint32_t> max_frames{};
    std::uint32_t shadow_resolution{render::default_shadow_resolution};
    std::optional<std::filesystem::path> gltf_scene_path{};
    std::optional<std::filesystem::path> scene_path{};
    spacetime::SpacetimeDemoMode spacetime_mode{
        spacetime::SpacetimeDemoMode::none};
    bool playground_ui{false};
};

[[nodiscard]] ApplicationConfig
parse_arguments(std::span<const char* const> args);

class Application {
  public:
    explicit Application(ApplicationConfig config);

    [[nodiscard]] int run(vk::ValidationReport* report = nullptr);

  private:
    ApplicationConfig config_;
};

} // namespace lg
