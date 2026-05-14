#include "vk/DescriptorIndexing.hpp"

namespace lg::vk {

bool supports_bindless_textures(const DescriptorIndexingSupport& support)
{
    return support.runtime_descriptor_array &&
           support.variable_descriptor_count && support.partially_bound &&
           support.update_after_bind &&
           support.sampled_image_non_uniform_indexing;
}

std::string descriptor_indexing_status(const DescriptorIndexingSupport& support)
{
    if (supports_bindless_textures(support)) {
        return "descriptor indexing bindless texture path is supported";
    }
    if (!support.runtime_descriptor_array) {
        return "descriptor indexing fallback: runtime descriptor arrays are "
               "not supported";
    }
    if (!support.variable_descriptor_count) {
        return "descriptor indexing fallback: variable descriptor counts are "
               "not supported";
    }
    if (!support.partially_bound) {
        return "descriptor indexing fallback: partially bound arrays are not "
               "supported";
    }
    if (!support.update_after_bind) {
        return "descriptor indexing fallback: update-after-bind is not "
               "supported";
    }
    return "descriptor indexing fallback: non-uniform sampled image indexing "
           "is not supported";
}

} // namespace lg::vk
