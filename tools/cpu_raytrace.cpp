#include "raytracing_cpu/CpuMeshTracer.hpp"
#include "raytracing_cpu/CpuRayTracer.hpp"

#include <chrono>
#include <filesystem>
#include <iostream>
#include <string_view>

int main(int argc, char** argv)
{
    const bool mesh_mode = argc > 1 && std::string_view{argv[1]} == "--mesh";
    const std::filesystem::path output_path =
        mesh_mode && argc > 2
            ? std::filesystem::path{argv[2]}
            : (argc > 1 && !mesh_mode
                   ? std::filesystem::path{argv[1]}
                   : std::filesystem::path{"cpu_raytrace.ppm"});

    const auto start = std::chrono::steady_clock::now();
    const auto image =
        mesh_mode
            ? lg::raycpu::render_mesh_scene_bvh(
                  lg::raycpu::make_default_mesh_scene(),
                  lg::raycpu::CpuRenderSettings{.width = 160U, .height = 90U})
            : lg::raycpu::render_analytic_scene(
                  lg::raycpu::make_default_sphere_scene(),
                  lg::raycpu::CpuRenderSettings{.width = 160U, .height = 90U});
    const auto elapsed = std::chrono::steady_clock::now() - start;
    lg::raycpu::write_ppm(image, output_path);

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
