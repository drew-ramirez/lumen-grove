#pragma once

#include <cstdint>

namespace lg::render {

inline constexpr std::uint32_t default_shadow_resolution = 1024;
inline constexpr std::uint32_t min_shadow_resolution = 256;
inline constexpr std::uint32_t max_shadow_resolution = 4096;

[[nodiscard]] std::uint32_t
clamp_shadow_resolution(std::uint32_t resolution) noexcept;

} // namespace lg::render
