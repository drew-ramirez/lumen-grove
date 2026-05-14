#pragma once

#include <string>

namespace lg::vk {

struct DescriptorIndexingSupport {
    bool runtime_descriptor_array{false};
    bool variable_descriptor_count{false};
    bool partially_bound{false};
    bool update_after_bind{false};
    bool sampled_image_non_uniform_indexing{false};
};

[[nodiscard]] bool
supports_bindless_textures(const DescriptorIndexingSupport& support);
[[nodiscard]] std::string
descriptor_indexing_status(const DescriptorIndexingSupport& support);

} // namespace lg::vk
