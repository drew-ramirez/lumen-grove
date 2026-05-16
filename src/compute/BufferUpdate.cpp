#include "compute/BufferUpdate.hpp"

#include <algorithm>
#include <cmath>

namespace lg::compute {

BufferUpdateSettings
clamp_buffer_update_settings(BufferUpdateSettings settings) noexcept
{
    settings.element_count = std::clamp(settings.element_count, 1U, 4096U);
    settings.amplitude = std::clamp(settings.amplitude, 0.0F, 8.0F);
    settings.frequency = std::clamp(settings.frequency, 0.0F, 16.0F);
    return settings;
}

BufferUpdateStats make_buffer_update_stats(BufferUpdateSettings settings,
                                           float time_seconds) noexcept
{
    settings = clamp_buffer_update_settings(settings);
    BufferUpdateStats stats{
        .element_count = settings.element_count,
        .groups = make_dispatch_groups(
            DispatchExtent{.x = settings.element_count, .y = 1U, .z = 1U},
            buffer_update_local_size),
    };

    for (std::uint32_t sample = 0; sample < buffer_update_sample_count;
         ++sample) {
        const std::uint32_t index =
            settings.element_count == 1U
                ? 0U
                : (sample * (settings.element_count - 1U)) /
                      (buffer_update_sample_count - 1U);
        const float phase = static_cast<float>(index) * 0.173F +
                            time_seconds * settings.frequency;
        const float value = std::sin(phase) * settings.amplitude;
        stats.samples.at(sample) = BufferUpdateSample{
            .index = index,
            .element =
                BufferUpdateElement{
                    .value = {value,
                              std::cos(phase) * settings.amplitude,
                              static_cast<float>(index),
                              1.0F},
                },
        };
    }

    return stats;
}

} // namespace lg::compute
