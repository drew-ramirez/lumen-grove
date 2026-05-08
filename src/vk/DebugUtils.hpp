#pragma once

#include <volk.h>

#include <cstdint>
#include <string_view>
#include <type_traits>

namespace lg::vk {

void set_object_name(VkDevice device,
                     VkObjectType object_type,
                     std::uint64_t object_handle,
                     std::string_view name);

template <typename Handle>
[[nodiscard]] std::uint64_t object_handle(Handle handle) noexcept
{
    if constexpr (std::is_pointer_v<Handle>) {
        return reinterpret_cast<std::uint64_t>(handle);
    } else {
        return static_cast<std::uint64_t>(handle);
    }
}

class ScopedCommandLabel {
  public:
    ScopedCommandLabel(VkCommandBuffer command_buffer,
                       std::string_view name,
                       float red,
                       float green,
                       float blue);
    ~ScopedCommandLabel();

    ScopedCommandLabel(const ScopedCommandLabel&) = delete;
    ScopedCommandLabel& operator=(const ScopedCommandLabel&) = delete;
    ScopedCommandLabel(ScopedCommandLabel&&) = delete;
    ScopedCommandLabel& operator=(ScopedCommandLabel&&) = delete;

  private:
    VkCommandBuffer command_buffer_{VK_NULL_HANDLE};
};

} // namespace lg::vk
