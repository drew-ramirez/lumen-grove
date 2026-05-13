#pragma once

#include "render/Handle.hpp"
#include "render/Materials.hpp"
#include "render/Mesh.hpp"

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

namespace lg::vk {
class Allocator;
class Device;
} // namespace lg::vk

namespace lg::assets {

enum class AssetKind {
    mesh,
    material,
};

[[nodiscard]] std::string_view asset_kind_name(AssetKind kind) noexcept;

struct AssetDebugRecord {
    AssetKind kind{AssetKind::mesh};
    std::string name{};
    std::filesystem::path source_path{};
    std::string content_hash{};
    std::uint32_t generation{0};
    bool alive{false};
    std::string last_error{};
};

struct AssetDebugSnapshot {
    std::vector<AssetDebugRecord> records{};
};

class AssetManager {
  public:
    AssetManager() = default;
    AssetManager(const vk::Device& device, const vk::Allocator& allocator);

    AssetManager(const AssetManager&) = delete;
    AssetManager& operator=(const AssetManager&) = delete;
    AssetManager(AssetManager&&) = delete;
    AssetManager& operator=(AssetManager&&) = delete;

    [[nodiscard]] render::MeshHandle
    add_mesh(std::string_view name,
             render::Mesh mesh,
             std::filesystem::path source_path = {});
    [[nodiscard]] render::MaterialHandle
    add_material(std::string_view name,
                 render::MaterialGpuData material,
                 std::filesystem::path source_path = {});

    [[nodiscard]] render::MeshHandle
    replace_mesh(render::MeshHandle handle,
                 std::string_view name,
                 render::Mesh mesh,
                 std::filesystem::path source_path = {});
    void destroy(render::MeshHandle handle) noexcept;
    void destroy(render::MaterialHandle handle) noexcept;

    [[nodiscard]] const render::Mesh*
    mesh(render::MeshHandle handle) const noexcept;
    [[nodiscard]] render::MaterialGpuData*
    material(render::MaterialHandle handle) noexcept;
    [[nodiscard]] const render::MaterialGpuData*
    material(render::MaterialHandle handle) const noexcept;

    [[nodiscard]] bool is_alive(render::MeshHandle handle) const noexcept;
    [[nodiscard]] bool is_alive(render::MaterialHandle handle) const noexcept;

    [[nodiscard]] AssetDebugSnapshot debug_snapshot() const;
    [[nodiscard]] std::size_t live_asset_count() const noexcept;

  private:
    template <typename Resource> struct Slot {
        Resource resource{};
        AssetDebugRecord debug{};
    };

    template <typename Handle, typename Resource>
    [[nodiscard]] Handle insert(std::vector<Slot<Resource>>& slots,
                                Resource resource,
                                AssetDebugRecord debug);

    template <typename Handle, typename Resource>
    [[nodiscard]] Resource* resolve(std::vector<Slot<Resource>>& slots,
                                    Handle handle) noexcept;

    template <typename Handle, typename Resource>
    [[nodiscard]] const Resource*
    resolve(const std::vector<Slot<Resource>>& slots,
            Handle handle) const noexcept;

    template <typename Handle, typename Resource>
    void destroy_slot(std::vector<Slot<Resource>>& slots,
                      Handle handle) noexcept;

    [[nodiscard]] AssetDebugRecord
    make_debug_record(AssetKind kind,
                      std::string_view name,
                      std::filesystem::path source_path,
                      std::uint32_t generation,
                      bool alive = true) const;

    const vk::Device* device_{nullptr};
    const vk::Allocator* allocator_{nullptr};
    std::vector<Slot<render::Mesh>> meshes_{};
    std::vector<Slot<render::MaterialGpuData>> materials_{};
};

} // namespace lg::assets