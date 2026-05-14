#pragma once

#include <cstdint>
#include <limits>

namespace lg::render {

inline constexpr std::uint32_t invalid_handle_index =
    std::numeric_limits<std::uint32_t>::max();

template <typename Tag> class Handle {
  public:
    constexpr Handle() = default;
    constexpr Handle(std::uint32_t index, std::uint32_t generation) noexcept
        : index_{index}, generation_{generation}
    {
    }

    [[nodiscard]] constexpr std::uint32_t index() const noexcept
    {
        return index_;
    }

    [[nodiscard]] constexpr std::uint32_t generation() const noexcept
    {
        return generation_;
    }

    [[nodiscard]] constexpr bool is_valid() const noexcept
    {
        return index_ != invalid_handle_index && generation_ != 0U;
    }

    [[nodiscard]] explicit constexpr operator bool() const noexcept
    {
        return is_valid();
    }

    friend constexpr bool operator==(Handle, Handle) noexcept = default;

  private:
    std::uint32_t index_{invalid_handle_index};
    std::uint32_t generation_{0};
};

struct MeshHandleTag {};
struct TextureHandleTag {};
struct CubemapHandleTag {};
struct MaterialHandleTag {};
struct SceneHandleTag {};
struct PipelineHandleTag {};
struct ImageHandleTag {};

using MeshHandle = Handle<MeshHandleTag>;
using TextureHandle = Handle<TextureHandleTag>;
using CubemapHandle = Handle<CubemapHandleTag>;
using MaterialHandle = Handle<MaterialHandleTag>;
using SceneHandle = Handle<SceneHandleTag>;
using PipelineHandle = Handle<PipelineHandleTag>;
using ImageHandle = Handle<ImageHandleTag>;

} // namespace lg::render
