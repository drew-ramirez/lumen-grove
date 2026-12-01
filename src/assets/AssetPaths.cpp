#include "assets/AssetPaths.hpp"

#include "LumenGroveRuntimePaths.hpp"

#include <stdexcept>
#include <system_error>

#ifdef _WIN32
#include <string>
#include <windows.h>
#endif

namespace lg::assets {
namespace {

std::filesystem::path executable_directory()
{
#ifdef _WIN32
    constexpr DWORD maximum_path = 32768;
    for (DWORD capacity = 512; capacity <= maximum_path; capacity *= 2) {
        std::wstring filename(capacity, L'\0');
        const auto length =
            GetModuleFileNameW(nullptr, filename.data(), capacity);
        if (length == 0) {
            break;
        }
        if (length < capacity) {
            filename.resize(length);
            return std::filesystem::path{filename}.parent_path();
        }
    }
#elif defined(__linux__)
    std::error_code error;
    const auto filename =
        std::filesystem::read_symlink("/proc/self/exe", error);
    if (!error) {
        return filename.parent_path();
    }
#endif
    return {};
}

std::filesystem::path
runtime_path(const std::filesystem::path& relative_path,
             const char* tree,
             const std::filesystem::path& development_root)
{
    if (relative_path.empty()) {
        throw std::runtime_error("Runtime path cannot be empty.");
    }
    if (relative_path.is_absolute()) {
        return relative_path;
    }
    static const auto executable = executable_directory();
    if (!executable.empty()) {
        const auto installed_root = executable / tree;
        std::error_code error;
        if (std::filesystem::is_directory(installed_root, error)) {
            return installed_root / relative_path;
        }
    }
    return development_root / relative_path;
}

} // namespace

std::filesystem::path asset_path(const std::filesystem::path& relative_path)
{
    return runtime_path(relative_path, "assets", development_assets);
}

std::filesystem::path shader_path(const std::filesystem::path& relative_path)
{
    return runtime_path(relative_path, "shaders", development_shaders);
}

std::filesystem::path data_path(const std::filesystem::path& relative_path)
{
    return runtime_path(relative_path, "data", development_data);
}

std::filesystem::path playable_room_path()
{
    return data_path("scenes/playable_room/room.lgscene.json");
}

std::filesystem::path
spacetime_data_path(const std::filesystem::path& relative_path)
{
    return runtime_path(
        relative_path, "data/spacetime", development_spacetime_data);
}

} // namespace lg::assets
