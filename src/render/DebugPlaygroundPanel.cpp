#include "render/DebugPlaygroundPanel.hpp"

#include <imgui.h>

#include <algorithm>
#include <cstdint>

namespace lg::render {
namespace {

void draw_compute_image(compute::ComputeImageSettings& settings,
                        VkDescriptorSet image_preview)
{
    ImGui::Checkbox("Run image preview", &settings.enabled);
    if (!settings.enabled) {
        return;
    }

    constexpr const char* modes[] = {"Gradient", "Difference"};
    int mode = static_cast<int>(settings.debug_mode);
    if (ImGui::Combo("Image mode", &mode, modes, 2)) {
        settings.debug_mode = static_cast<std::uint32_t>(mode);
    }
    if (image_preview != VK_NULL_HANDLE) {
        const auto texture = static_cast<ImTextureID>(
            reinterpret_cast<std::uintptr_t>(image_preview));
        const auto width = std::max(1.0F, ImGui::GetContentRegionAvail().x);
        ImGui::Image(texture, {width, width * 9.0F / 16.0F});
    }
}

void draw_particles(compute::ParticleSimSettings& particles,
                    compute::SimulationControls& simulation)
{
    ImGui::Checkbox("Preview particles", &particles.preview_enabled);
    if (!particles.preview_enabled) {
        return;
    }

    constexpr std::uint32_t min_count = 1;
    constexpr std::uint32_t max_count = 65536;
    ImGui::SliderScalar("Particle count",
                        ImGuiDataType_U32,
                        &particles.particle_count,
                        &min_count,
                        &max_count);
    ImGui::SliderFloat(
        "Lifetime", &particles.lifetime_seconds, 0.25F, 16.0F, "%.2f s");
    ImGui::SliderFloat("Spawn radius", &particles.spawn_radius, 0.0F, 8.0F);
    ImGui::SliderFloat("Initial speed", &particles.initial_speed, 0.0F, 8.0F);
    particles = compute::clamp_particle_sim_settings(particles);

    ImGui::Separator();
    ImGui::InputScalar("Seed", ImGuiDataType_U32, &simulation.seed);
    constexpr float milliseconds_per_second = 1000.0F;
    float step_time = simulation.fixed_dt * milliseconds_per_second;
    if (ImGui::SliderFloat("Step time",
                           &step_time,
                           milliseconds_per_second / 240.0F,
                           milliseconds_per_second / 15.0F,
                           "%.2f ms")) {
        simulation.fixed_dt = step_time / milliseconds_per_second;
    }
    simulation = compute::clamp_simulation_controls(simulation);

    ImGui::Checkbox("Pause", &simulation.paused);
    ImGui::BeginDisabled(!simulation.paused);
    if (ImGui::Button("Step once")) {
        simulation.step_once = true;
    }
    ImGui::EndDisabled();
    ImGui::SameLine();
    if (ImGui::Button("Reset particles")) {
        simulation.reset_requested = true;
    }
}

} // namespace

void build_playground_panel(bool& open,
                            compute::ComputeImageSettings& compute_image,
                            compute::ParticleSimSettings& particles,
                            compute::SimulationControls& simulation,
                            VkDescriptorSet image_preview)
{
    if (!open) {
        return;
    }

    const auto origin = ImGui::GetMainViewport()->WorkPos;
    ImGui::SetNextWindowPos({origin.x + 16.0F, origin.y + 72.0F},
                            ImGuiCond_FirstUseEver);
    ImGui::SetNextWindowSize({400.0F, 420.0F}, ImGuiCond_FirstUseEver);
    if (ImGui::Begin("Playground", &open) &&
        ImGui::BeginTabBar("Experiments")) {
        if (ImGui::BeginTabItem("Compute image")) {
            draw_compute_image(compute_image, image_preview);
            ImGui::EndTabItem();
        }
        if (ImGui::BeginTabItem("Particles")) {
            draw_particles(particles, simulation);
            ImGui::EndTabItem();
        }
        ImGui::EndTabBar();
    }
    ImGui::End();
}

} // namespace lg::render
