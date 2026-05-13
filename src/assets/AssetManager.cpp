#include "assets/AssetManager.hpp"

#include <algorithm>
#include <cstddef>
#include <filesystem>
#include <sstream>
#include <stdexcept>
#include <string>
#include <utility>

namespace lg::assets {
namespace {

[[nodiscard]] std::uint32_t next_generation(std::uint32_t generation) noexcept
{
    return generation == 0U ? 1U : generation + 1U;
}

[[nodiscard]] std::string cheap_content_hash(const std::filesystem::path& path)
{
    if (path.empty()) {
        return {};
    }

    std::error_code error{};
    const auto size = std::filesystem::file_size(path, error);
    if (error) {
        return {};
    }

    const auto stamp = std::filesystem::last_write_time(path, error);
    const auto stamp_count = error ? 0 : stamp.time_since_epoch().count();
    const auto input = path.generic_string() + "#" + std::to_string(size) +
                       "#" + std::to_string(stamp_count);
    const auto hash = std::hash<std::string>{}(input);

    std::ostringstream stream{};
    stream << std::hex << hash;
    return stream.str();
}

} // namespace

std::string_view asset_kind_name(AssetKind kind) noexcept
{
    switch (kind) {
    case AssetKind::mesh:
        return "mesh";
    case AssetKind::material:
        return "material";
    }
    return "unknown";
}

AssetManager::AssetManager(const vk::Device& device,
                           const vk::Allocator& allocator)
    : device_{&device}, allocator_{&allocator}
{
}

render::MeshHandle AssetManager::add_mesh(std::string_view name,
                                          render::Mesh mesh,
                                          std::filesystem::path source_path)
{
    return insert<render::MeshHandle>(
        meshes_,
        std::move(mesh),
        make_debug_record(AssetKind::mesh, name, std::move(source_path), 1U));
}

render::MaterialHandle
AssetManager::add_material(std::string_view name,
                           render::MaterialGpuData material,
                           std::filesystem::path source_path)
{
    return insert<render::MaterialHandle>(
        materials_,
        material,
        make_debug_record(
            AssetKind::material, name, std::move(source_path), 1U));
}

render::MeshHandle AssetManager::replace_mesh(render::MeshHandle handle,
                                              std::string_view name,
                                              render::Mesh mesh,
                                              std::filesystem::path source_path)
{
    if (handle.index() >= meshes_.size()) {
        throw std::runtime_error("Cannot replace an unknown mesh handle.");
    }

    auto& slot = meshes_[handle.index()];
    const auto generation = next_generation(slot.debug.generation);
    slot.resource = std::move(mesh);
    slot.debug = make_debug_record(
        AssetKind::mesh, name, std::move(source_path), generation);
    return render::MeshHandle{handle.index(), generation};
}

void AssetManager::destroy(render::MeshHandle handle) noexcept
{
    destroy_slot(meshes_, handle);
}

void AssetManager::destroy(render::MaterialHandle handle) noexcept
{
    destroy_slot(materials_, handle);
}

const render::Mesh* AssetManager::mesh(render::MeshHandle handle) const noexcept
{
    return resolve(meshes_, handle);
}

render::MaterialGpuData*
AssetManager::material(render::MaterialHandle handle) noexcept
{
    return resolve(materials_, handle);
}

const render::MaterialGpuData*
AssetManager::material(render::MaterialHandle handle) const noexcept
{
    return resolve(materials_, handle);
}

bool AssetManager::is_alive(render::MeshHandle handle) const noexcept
{
    return mesh(handle) != nullptr;
}

bool AssetManager::is_alive(render::MaterialHandle handle) const noexcept
{
    return material(handle) != nullptr;
}

AssetDebugSnapshot AssetManager::debug_snapshot() const
{
    AssetDebugSnapshot snapshot{};
    const auto append = [&snapshot](const auto& slots) {
        for (const auto& slot : slots) {
            snapshot.records.push_back(slot.debug);
        }
    };

    append(meshes_);
    append(materials_);

    std::stable_sort(
        snapshot.records.begin(),
        snapshot.records.end(),
        [](const AssetDebugRecord& left, const AssetDebugRecord& right) {
            if (left.kind != right.kind) {
                return asset_kind_name(left.kind) < asset_kind_name(right.kind);
            }
            return left.name < right.name;
        });
    return snapshot;
}

std::size_t AssetManager::live_asset_count() const noexcept
{
    const auto count_alive = [](const auto& slots) {
        return static_cast<std::size_t>(
            std::count_if(slots.begin(), slots.end(), [](const auto& slot) {
                return slot.debug.alive;
            }));
    };
    return count_alive(meshes_) + count_alive(materials_);
}

template <typename Handle, typename Resource>
Handle AssetManager::insert(std::vector<Slot<Resource>>& slots,
                            Resource resource,
                            AssetDebugRecord debug)
{
    for (std::size_t index = 0; index < slots.size(); ++index) {
        auto& slot = slots[index];
        if (!slot.debug.alive) {
            debug.generation = next_generation(slot.debug.generation);
            slot.resource = std::move(resource);
            slot.debug = std::move(debug);
            return Handle{static_cast<std::uint32_t>(index),
                          slot.debug.generation};
        }
    }

    slots.push_back(Slot<Resource>{
        .resource = std::move(resource),
        .debug = std::move(debug),
    });
    return Handle{static_cast<std::uint32_t>(slots.size() - 1U),
                  slots.back().debug.generation};
}

template <typename Handle, typename Resource>
Resource* AssetManager::resolve(std::vector<Slot<Resource>>& slots,
                                Handle handle) noexcept
{
    if (!handle.is_valid() || handle.index() >= slots.size()) {
        return nullptr;
    }

    auto& slot = slots[handle.index()];
    if (!slot.debug.alive || slot.debug.generation != handle.generation()) {
        return nullptr;
    }
    return &slot.resource;
}

template <typename Handle, typename Resource>
const Resource* AssetManager::resolve(const std::vector<Slot<Resource>>& slots,
                                      Handle handle) const noexcept
{
    if (!handle.is_valid() || handle.index() >= slots.size()) {
        return nullptr;
    }

    const auto& slot = slots[handle.index()];
    if (!slot.debug.alive || slot.debug.generation != handle.generation()) {
        return nullptr;
    }
    return &slot.resource;
}

template <typename Handle, typename Resource>
void AssetManager::destroy_slot(std::vector<Slot<Resource>>& slots,
                                Handle handle) noexcept
{
    if (!handle.is_valid() || handle.index() >= slots.size()) {
        return;
    }

    auto& slot = slots[handle.index()];
    if (slot.debug.generation != handle.generation()) {
        return;
    }

    slot.resource = Resource{};
    slot.debug.alive = false;
    slot.debug.generation = next_generation(slot.debug.generation);
}

AssetDebugRecord
AssetManager::make_debug_record(AssetKind kind,
                                std::string_view name,
                                std::filesystem::path source_path,
                                std::uint32_t generation,
                                bool alive) const
{
    const auto hash = cheap_content_hash(source_path);
    return AssetDebugRecord{
        .kind = kind,
        .name = std::string{name},
        .source_path = std::move(source_path),
        .content_hash = hash,
        .generation = generation,
        .alive = alive,
        .last_error = {},
    };
}

} // namespace lg::assets