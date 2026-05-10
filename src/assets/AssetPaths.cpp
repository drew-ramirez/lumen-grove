#include "assets/AssetPaths.hpp"

#include <stdexcept>

namespace lg::assets {

std::filesystem::path asset_path(const std::filesystem::path& relative_path)
{
    if (relative_path.empty()) {
        throw std::runtime_error("Asset path cannot be empty.");
    }
    if (relative_path.is_absolute()) {
        return relative_path;
    }
    return std::filesystem::path{LG_ASSET_DIR} / relative_path;
}

} // namespace lg::assets
