#include "vk/PipelineCache.hpp"

#include "core/Logger.hpp"
#include "vk/DebugUtils.hpp"
#include "vk/Device.hpp"

#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cstdlib>
#include <fstream>
#include <stdexcept>
#include <string>
#include <system_error>
#include <utility>
#include <vector>

namespace lg::vk {
namespace {

constexpr std::size_t header_size = 32;
constexpr std::size_t maximum_cache_size = 64 * 1024 * 1024;
constexpr std::array<std::uint8_t, 4> cache_tag{'L', 'G', 'C', '1'};
constexpr std::size_t trailer_size = cache_tag.size() + sizeof(std::uint32_t);

[[nodiscard]] std::uint32_t
read_u32(std::span<const std::uint8_t, 4> bytes) noexcept
{
    return std::uint32_t{bytes[0]} | (std::uint32_t{bytes[1]} << 8U) |
           (std::uint32_t{bytes[2]} << 16U) | (std::uint32_t{bytes[3]} << 24U);
}

[[nodiscard]] std::uint32_t
checksum(std::span<const std::uint8_t> bytes) noexcept
{
    std::uint32_t hash = 2166136261U;
    for (const auto byte : bytes) {
        hash = (hash ^ byte) * 16777619U;
    }
    return hash;
}

#ifdef _WIN32
[[nodiscard]] std::filesystem::path environment_path(const wchar_t* name)
{
    wchar_t* value = nullptr;
    std::size_t size = 0;
    if (_wdupenv_s(&value, &size, name) != 0) {
        return {};
    }
    const std::unique_ptr<wchar_t, decltype(&std::free)> owned_value{
        value, &std::free};
    return value != nullptr ? std::filesystem::path{value}
                            : std::filesystem::path{};
}
#else
[[nodiscard]] std::filesystem::path environment_path(const char* name)
{
    const auto* value = std::getenv(name);
    return value != nullptr ? std::filesystem::path{value}
                            : std::filesystem::path{};
}
#endif

[[nodiscard]] std::vector<std::uint8_t>
read_cache_file(const std::filesystem::path& path,
                const VkPhysicalDeviceProperties& properties)
{
    if (path.empty()) {
        return {};
    }
    std::ifstream file{path, std::ios::binary | std::ios::ate};
    if (!file) {
        return {};
    }
    const auto size = static_cast<std::streamoff>(file.tellg());
    if (size < static_cast<std::streamoff>(header_size + trailer_size) ||
        size > static_cast<std::streamoff>(maximum_cache_size + trailer_size)) {
        log().warn("Ignoring invalid Vulkan pipeline cache file size");
        return {};
    }

    std::vector<std::uint8_t> bytes(static_cast<std::size_t>(size));
    file.seekg(0);
    if (!file.read(reinterpret_cast<char*>(bytes.data()),
                   static_cast<std::streamsize>(bytes.size()))) {
        log().warn("Could not read Vulkan pipeline cache");
        return {};
    }

    // Keep Vulkan's header first and verify the full blob before handing it to
    // the driver. The application trailer is never passed to Vulkan.
    const auto packed = std::span<const std::uint8_t>{bytes};
    const auto trailer = packed.last<trailer_size>();
    const auto blob = packed.first(packed.size() - trailer_size);
    if (!std::ranges::equal(cache_tag, trailer.first<cache_tag.size()>()) ||
        read_u32(trailer.last<4>()) != checksum(blob) ||
        !is_compatible_pipeline_cache(blob, properties)) {
        log().warn("Ignoring invalid or incompatible Vulkan pipeline cache");
        return {};
    }
    bytes.resize(blob.size());
    return bytes;
}

[[nodiscard]] bool write_cache_file(const std::filesystem::path& path,
                                    std::span<const std::uint8_t> blob)
{
    std::error_code error;
    if (const auto parent = path.parent_path(); !parent.empty()) {
        std::filesystem::create_directories(parent, error);
        if (error) {
            return false;
        }
    }

    // A separate staging directory keeps concurrent writers from sharing a
    // temporary file. The final rename stays on the destination filesystem.
    static std::atomic_uint64_t sequence{0};
    auto staging_directory = path;
    staging_directory +=
        ".tmp-" +
        std::to_string(
            std::chrono::steady_clock::now().time_since_epoch().count()) +
        "-" + std::to_string(sequence.fetch_add(1, std::memory_order_relaxed));
    const auto staging_file = staging_directory / "cache";
    if (!std::filesystem::create_directory(staging_directory, error)) {
        return false;
    }

    const auto hash = checksum(blob);
    const std::array hash_bytes{
        static_cast<std::uint8_t>(hash),
        static_cast<std::uint8_t>(hash >> 8U),
        static_cast<std::uint8_t>(hash >> 16U),
        static_cast<std::uint8_t>(hash >> 24U),
    };
    std::ofstream file{staging_file, std::ios::binary};
    file.write(reinterpret_cast<const char*>(blob.data()),
               static_cast<std::streamsize>(blob.size()));
    file.write(reinterpret_cast<const char*>(cache_tag.data()),
               static_cast<std::streamsize>(cache_tag.size()));
    file.write(reinterpret_cast<const char*>(hash_bytes.data()),
               static_cast<std::streamsize>(hash_bytes.size()));
    file.close();
    if (file) {
        std::filesystem::rename(staging_file, path, error);
    }
    const bool saved = file && !error;
    std::filesystem::remove(staging_file, error);
    std::filesystem::remove(staging_directory, error);
    return saved;
}

} // namespace

std::filesystem::path default_pipeline_cache_path()
{
#ifdef _WIN32
    auto override_path = environment_path(L"LG_PIPELINE_CACHE_PATH");
    if (!override_path.empty()) {
        return override_path;
    }
    auto root = environment_path(L"LOCALAPPDATA");
#else
    auto override_path = environment_path("LG_PIPELINE_CACHE_PATH");
    if (!override_path.empty()) {
        return override_path;
    }
    auto root = environment_path("XDG_CACHE_HOME");
    if (root.empty()) {
        if (const auto home = environment_path("HOME"); !home.empty()) {
            root = home / ".cache";
        }
    }
#endif
    return root.empty() ? std::filesystem::path{}
                        : root / "LumenGrove" / "pipeline-cache.bin";
}

bool is_compatible_pipeline_cache(
    std::span<const std::uint8_t> bytes,
    const VkPhysicalDeviceProperties& properties) noexcept
{
    return bytes.size() >= header_size &&
           read_u32(bytes.first<4>()) == header_size &&
           read_u32(bytes.subspan<4, 4>()) ==
               VK_PIPELINE_CACHE_HEADER_VERSION_ONE &&
           read_u32(bytes.subspan<8, 4>()) == properties.vendorID &&
           read_u32(bytes.subspan<12, 4>()) == properties.deviceID &&
           std::ranges::equal(bytes.subspan<16, VK_UUID_SIZE>(),
                              properties.pipelineCacheUUID);
}

PipelineCache::PipelineCache(const Device& device,
                             std::filesystem::path cache_path)
    : device_{device.logical_device()}, cache_path_{std::move(cache_path)}
{
    vkGetPhysicalDeviceProperties(device.physical_device(), &properties_);
    const auto bytes = read_cache_file(cache_path_, properties_);
    VkPipelineCacheCreateInfo info{
        .sType = VK_STRUCTURE_TYPE_PIPELINE_CACHE_CREATE_INFO,
        .pNext = nullptr,
        .flags = 0,
        .initialDataSize = bytes.size(),
        .pInitialData = bytes.empty() ? nullptr : bytes.data(),
    };
    auto result = vkCreatePipelineCache(device_, &info, nullptr, &cache_);
    if (result != VK_SUCCESS && !bytes.empty()) {
        log().warn("Vulkan rejected the saved pipeline cache. Starting cold.");
        info.initialDataSize = 0;
        info.pInitialData = nullptr;
        result = vkCreatePipelineCache(device_, &info, nullptr, &cache_);
    }
    if (result != VK_SUCCESS) {
        cache_ = VK_NULL_HANDLE;
        log().warn("Could not create a Vulkan pipeline cache: {}",
                   static_cast<int>(result));
        return;
    }

    try {
        set_object_name(device_,
                        VK_OBJECT_TYPE_PIPELINE_CACHE,
                        object_handle(cache_),
                        "Vulkan Pipeline Cache");
        if (info.initialDataSize != 0) {
            log().info("Loaded Vulkan pipeline cache");
        }
    } catch (...) {
        vkDestroyPipelineCache(device_, cache_, nullptr);
        throw;
    }
}

PipelineCache::~PipelineCache()
{
    if (cache_ == VK_NULL_HANDLE) {
        return;
    }
    try {
        save();
    } catch (...) {
        // Persistence is optional during teardown.
    }
    vkDestroyPipelineCache(device_, cache_, nullptr);
}

void PipelineCache::save() const
{
    if (cache_path_.empty()) {
        return;
    }
    std::size_t size = 0;
    if (vkGetPipelineCacheData(device_, cache_, &size, nullptr) != VK_SUCCESS ||
        size < header_size || size > maximum_cache_size) {
        return;
    }
    std::vector<std::uint8_t> bytes(size);
    if (vkGetPipelineCacheData(device_, cache_, &size, bytes.data()) !=
            VK_SUCCESS ||
        size > bytes.size()) {
        return;
    }
    bytes.resize(size);
    if (is_compatible_pipeline_cache(bytes, properties_) &&
        !write_cache_file(cache_path_, bytes)) {
        log().warn("Could not save Vulkan pipeline cache");
    }
}

render::PipelineHandle
PipelineCache::intern(const render::RenderStateDesc& desc)
{
    return intern_entry(desc).handle;
}

PipelineView
PipelineCache::get_or_create(VkDevice device,
                             const GraphicsPipelineCreateInfo& create_info)
{
    if (device_ != VK_NULL_HANDLE && device != device_) {
        throw std::invalid_argument(
            "Pipeline cache belongs to another Vulkan device.");
    }
    auto& entry = intern_entry(create_info.render_state);
    if (entry.pipeline == nullptr) {
        entry.pipeline =
            std::make_unique<GraphicsPipeline>(device, create_info, cache_);
    }
    return PipelineView{
        .handle = entry.handle,
        .pipeline = entry.pipeline.get(),
    };
}

PipelineCache::Entry&
PipelineCache::intern_entry(const render::RenderStateDesc& desc)
{
    const auto handle = render::PipelineHandle{
        static_cast<std::uint32_t>(entries_.size()),
        1U,
    };
    return entries_.try_emplace(desc, Entry{.handle = handle}).first->second;
}

} // namespace lg::vk
