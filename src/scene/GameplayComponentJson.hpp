#pragma once

#include "scene/GameplayComponents.hpp"

#include <nlohmann/json_fwd.hpp>

namespace lg::scene {

[[nodiscard]] GameplayComponents
decode_gameplay_components(const nlohmann::json& entity);

void encode_gameplay_components(nlohmann::json& entity,
                                const GameplayComponents& components);

} // namespace lg::scene
