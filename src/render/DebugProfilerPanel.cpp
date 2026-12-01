#include "render/DebugProfilerPanel.hpp"

#include <imgui.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <functional>
#include <optional>

namespace lg::render {
namespace {

constexpr double frame_budget_ms = 1000.0 / 60.0;
constexpr double bytes_per_mib = 1024.0 * 1024.0;

[[nodiscard]] std::optional<double>
completed_gpu_time(const RendererStats& stats)
{
    if (stats.gpu_timestamps_supported &&
        (stats.gpu_frame_time_ms > 0.0 || !stats.gpu_pass_timings.empty()) &&
        std::isfinite(stats.gpu_frame_time_ms)) {
        return stats.gpu_frame_time_ms;
    }
    return std::nullopt;
}

template <typename SampleAt>
[[nodiscard]] std::optional<std::size_t>
draw_frame_graph(ImVec2 size,
                 std::size_t count,
                 std::optional<std::size_t> selected,
                 bool interactive,
                 SampleAt sample_at)
{
    std::optional<std::size_t> clicked;
    if (interactive) {
        const bool pressed = ImGui::InvisibleButton("##frame-time-graph", size);
        if (count != 0 && ImGui::IsItemHovered()) {
            const auto fraction = std::clamp(
                (ImGui::GetIO().MousePos.x - ImGui::GetItemRectMin().x) /
                    size.x,
                0.0F,
                1.0F);
            const auto index = static_cast<std::size_t>(
                std::lround(fraction * static_cast<float>(count - 1)));
            ImGui::SetTooltip(
                "Frame %zu  %.2f ms", index + 1, sample_at(index));
            if (pressed) {
                clicked = index;
                selected = index;
            }
        }
    } else {
        ImGui::Dummy(size);
    }

    auto* draw_list = ImGui::GetWindowDrawList();
    const auto min = ImGui::GetItemRectMin();
    const auto max = ImGui::GetItemRectMax();
    draw_list->AddRectFilled(
        min, max, ImGui::GetColorU32(ImGuiCol_FrameBg), 3.0F);
    draw_list->PushClipRect(min, max, true);

    double top_ms = 2.0 * frame_budget_ms;
    for (std::size_t index = 0; index < count; ++index) {
        top_ms = std::max(top_ms, sample_at(index));
    }
    const auto y_at = [&](double ms) {
        return max.y - size.y * static_cast<float>(ms / top_ms);
    };
    const auto x_at = [&](std::size_t index) {
        const auto intervals = std::max(count, std::size_t{2}) - 1;
        return min.x + 0.5F +
               std::max(size.x - 1.0F, 0.0F) * static_cast<float>(index) /
                   static_cast<float>(intervals);
    };
    const float budget_y = y_at(frame_budget_ms);
    constexpr auto budget_color = IM_COL32(230, 170, 70, 230);
    draw_list->AddLine({min.x, budget_y}, {max.x, budget_y}, budget_color);
    const auto plot_color = ImGui::GetColorU32(ImGuiCol_PlotLines);
    if (count == 1) {
        draw_list->AddCircleFilled(
            {x_at(0), y_at(sample_at(0))}, 2.0F, plot_color);
    }
    for (std::size_t index = 1; index < count; ++index) {
        draw_list->AddLine({x_at(index - 1), y_at(sample_at(index - 1))},
                           {x_at(index), y_at(sample_at(index))},
                           plot_color,
                           1.5F);
    }
    if (selected) {
        const float cursor_x = x_at(*selected);
        draw_list->AddLine({cursor_x, min.y},
                           {cursor_x, max.y},
                           ImGui::GetColorU32(ImGuiCol_Text));
    }
    draw_list->PopClipRect();
    return clicked;
}

void draw_device_memory(const tools::GpuMemoryBudget& memory)
{
    double usage_mib = 0.0;
    double budget_mib = 0.0;
    const auto heaps =
        std::min<std::size_t>(memory.heap_count, memory.heaps.size());
    for (std::size_t index = 0; index < heaps; ++index) {
        const auto& heap = memory.heaps[index];
        if (heap.device_local) {
            usage_mib += static_cast<double>(heap.usage_bytes) / bytes_per_mib;
            budget_mib +=
                static_cast<double>(heap.budget_bytes) / bytes_per_mib;
        }
    }
    if (budget_mib > 0.0) {
        ImGui::Text("Device-local memory %.0f / %.0f MiB%s",
                    usage_mib,
                    budget_mib,
                    memory.driver_reported ? "" : " (estimated)");
    } else {
        ImGui::TextDisabled("Device memory budget unavailable");
    }
}

} // namespace

void DebugProfilerPanel::draw(bool& hud_open,
                              bool& profiler_open,
                              const RendererStats& stats)
{
    if (!hud_open && !profiler_open) {
        return;
    }

    const bool valid_sample =
        std::isfinite(stats.frame_time_ms) && stats.frame_time_ms > 0.0;
    if (hud_open) {
        if (valid_sample) {
            hud_samples_[hud_next_] = stats.frame_time_ms;
            hud_next_ = (hud_next_ + 1) % hud_capacity;
            hud_size_ = std::min(hud_size_ + 1, hud_capacity);
        }
        draw_hud(stats);
    }
    if (profiler_open) {
        if (recording_ && valid_sample) {
            auto& sample = captures_[capture_next_];
            sample.frame_time_ms = stats.frame_time_ms;
            sample.gpu_time_ms = completed_gpu_time(stats);
            sample.passes.assign(stats.gpu_pass_timings.begin(),
                                 stats.gpu_pass_timings.end());
            std::ranges::sort(sample.passes,
                              std::ranges::greater{},
                              &tools::GpuPassTiming::gpu_time_ms);
            capture_next_ = (capture_next_ + 1) % capture_capacity;
            capture_size_ = std::min(capture_size_ + 1, capture_capacity);
            selected_capture_ = capture_size_ - 1;
        }
        draw_profiler(profiler_open, stats.gpu_memory);
    }
}

void DebugProfilerPanel::draw_hud(const RendererStats& stats)
{
    const auto* viewport = ImGui::GetMainViewport();
    const float em = ImGui::GetFontSize();
    ImGui::SetNextWindowPos(
        {viewport->WorkPos.x + viewport->WorkSize.x - 0.5F * em,
         viewport->WorkPos.y + 0.5F * em},
        ImGuiCond_Always,
        {1.0F, 0.0F});
    ImGui::SetNextWindowBgAlpha(0.86F);
    constexpr auto flags =
        ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_AlwaysAutoResize |
        ImGuiWindowFlags_NoInputs | ImGuiWindowFlags_NoFocusOnAppearing |
        ImGuiWindowFlags_NoSavedSettings;
    if (ImGui::Begin("Performance HUD", nullptr, flags)) {
        if (hud_size_ != 0) {
            const auto latest = (hud_next_ + hud_capacity - 1) % hud_capacity;
            ImGui::Text("Frame %.2f ms", hud_samples_[latest]);
        } else {
            ImGui::TextDisabled("Waiting for frame timing");
        }
        if (const auto gpu_ms = completed_gpu_time(stats)) {
            ImGui::SameLine();
            ImGui::Text("GPU %.2f ms", *gpu_ms);
        }
        const auto oldest =
            (hud_next_ + hud_capacity - hud_size_) % hud_capacity;
        (void)draw_frame_graph(
            {13.0F * em, 2.3F * em},
            hud_size_,
            std::nullopt,
            false,
            [&](std::size_t index) {
                return hud_samples_[(oldest + index) % hud_capacity];
            });
    }
    ImGui::End();
}

const DebugProfilerPanel::Capture&
DebugProfilerPanel::capture_at(std::size_t index) const noexcept
{
    const auto oldest =
        (capture_next_ + capture_capacity - capture_size_) % capture_capacity;
    return captures_[(oldest + index) % capture_capacity];
}

void DebugProfilerPanel::draw_profiler(bool& open,
                                       const tools::GpuMemoryBudget& memory)
{
    const float em = ImGui::GetFontSize();
    const auto* viewport = ImGui::GetMainViewport();
    ImGui::SetNextWindowPos(
        {viewport->WorkPos.x + viewport->WorkSize.x * 0.5F,
         viewport->WorkPos.y + viewport->WorkSize.y - 12.0F},
        ImGuiCond_FirstUseEver,
        {0.5F, 1.0F});
    ImGui::SetNextWindowSize({25.0F * em, 19.0F * em}, ImGuiCond_FirstUseEver);
    if (!ImGui::Begin("Profiler", &open)) {
        ImGui::End();
        return;
    }

    if (ImGui::Button(recording_ ? "Pause capture" : "Resume capture")) {
        recording_ = !recording_;
    }
    ImGui::SameLine();
    ImGui::BeginDisabled(capture_size_ == 0);
    if (ImGui::Button("Slowest frame")) {
        selected_capture_ = 0;
        for (std::size_t index = 1; index < capture_size_; ++index) {
            if (capture_at(index).frame_time_ms >
                capture_at(selected_capture_).frame_time_ms) {
                selected_capture_ = index;
            }
        }
        recording_ = false;
    }
    ImGui::EndDisabled();
    ImGui::TextDisabled("60 FPS target  %.1f ms", frame_budget_ms);
    if (const auto frame = draw_frame_graph(
            {std::max(ImGui::GetContentRegionAvail().x, 1.0F), 4.5F * em},
            capture_size_,
            capture_size_ != 0 ? std::optional{selected_capture_}
                               : std::nullopt,
            true,
            [&](std::size_t index) {
                return capture_at(index).frame_time_ms;
            })) {
        selected_capture_ = *frame;
        recording_ = false;
    }

    if (capture_size_ == 0) {
        ImGui::TextDisabled("Waiting for frame timing");
    } else {
        int frame = static_cast<int>(selected_capture_ + 1);
        if (ImGui::SliderInt(
                "Frame", &frame, 1, static_cast<int>(capture_size_))) {
            selected_capture_ = static_cast<std::size_t>(frame - 1);
            recording_ = false;
        }
        const auto& capture = capture_at(selected_capture_);
        ImGui::Text("Frame %.2f ms", capture.frame_time_ms);
        if (capture.gpu_time_ms) {
            ImGui::SameLine();
            ImGui::Text("Completed GPU frame %.2f ms", *capture.gpu_time_ms);
        } else {
            ImGui::TextDisabled("GPU timings unavailable for this sample");
        }
    }
    draw_device_memory(memory);

    if (capture_size_ != 0 && !capture_at(selected_capture_).passes.empty() &&
        ImGui::BeginTable("GPU passes", 2, ImGuiTableFlags_RowBg)) {
        ImGui::TableSetupColumn("GPU pass");
        ImGui::TableSetupColumn("Time (ms)", ImGuiTableColumnFlags_WidthFixed);
        ImGui::TableHeadersRow();
        for (const auto& pass : capture_at(selected_capture_).passes) {
            ImGui::TableNextRow();
            ImGui::TableSetColumnIndex(0);
            ImGui::TextUnformatted(pass.name.c_str());
            ImGui::TableSetColumnIndex(1);
            ImGui::Text("%.3f", pass.gpu_time_ms);
        }
        ImGui::EndTable();
    }

    ImGui::End();
}

} // namespace lg::render
