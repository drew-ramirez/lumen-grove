#pragma once

#include <filesystem>

namespace lg::assets {

[[nodiscard]] std::filesystem::path
asset_path(const std::filesystem::path& relative_path);

[[nodiscard]] std::filesystem::path
shader_path(const std::filesystem::path& relative_path);

[[nodiscard]] std::filesystem::path
data_path(const std::filesystem::path& relative_path);

[[nodiscard]] std::filesystem::path playable_room_path();

[[nodiscard]] std::filesystem::path
spacetime_data_path(const std::filesystem::path& relative_path);

} // namespace lg::assets
