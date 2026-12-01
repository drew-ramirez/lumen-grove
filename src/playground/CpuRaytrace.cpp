#include "playground/CpuRaytrace.hpp"

#include "raytracing_cpu/CpuMeshTracer.hpp"
#include "raytracing_cpu/CpuRayTracer.hpp"

#include <chrono>
#include <filesystem>
#include <iostream>
#include <string_view>

namespace lg::playground {

int run_cpu_raytrace(std::span<const char* const> arguments)
{
    const bool mesh_mode =
        !arguments.empty() && std::string_view{arguments.front()} == "--mesh";
    const auto output_argument = mesh_mode ? arguments.subspan(1) : arguments;
    const std::filesystem::path output_path =
        output_argument.empty()
            ? std::filesystem::path{"cpu_raytrace.ppm"}
            : std::filesystem::path{output_argument.front()};

    const auto start = std::chrono::steady_clock::now();
    const auto image =
        mesh_mode
            ? raycpu::render_mesh_scene_bvh(
                  raycpu::make_default_mesh_scene(),
                  raycpu::CpuRenderSettings{.width = 160U, .height = 90U})
            : raycpu::render_analytic_scene(
                  raycpu::make_default_sphere_scene(),
                  raycpu::CpuRenderSettings{.width = 160U, .height = 90U});
    const auto elapsed = std::chrono::steady_clock::now() - start;
    raycpu::write_ppm(image, output_path);

    const auto elapsed_ms =
        std::chrono::duration<double, std::milli>{elapsed}.count();
    std::cout << "Wrote " << output_path.string() << " (" << image.width << "x"
              << image.height << ") in " << elapsed_ms << " ms";
    if (mesh_mode) {
        std::cout << " using BVH mesh mode";
    }
    std::cout << '\n';
    return 0;
}

} // namespace lg::playground
