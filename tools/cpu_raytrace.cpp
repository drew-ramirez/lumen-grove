#include "raytracing_cpu/CpuRayTracer.hpp"

#include <chrono>
#include <filesystem>
#include <iostream>

int main(int argc, char** argv)
{
    const std::filesystem::path output_path =
        argc > 1 ? std::filesystem::path{argv[1]}
                 : std::filesystem::path{"cpu_raytrace.ppm"};

    const auto scene = lg::raycpu::make_default_sphere_scene();
    const auto start = std::chrono::steady_clock::now();
    const auto image = lg::raycpu::render_analytic_scene(
        scene, lg::raycpu::CpuRenderSettings{.width = 160U, .height = 90U});
    const auto elapsed = std::chrono::steady_clock::now() - start;
    lg::raycpu::write_ppm(image, output_path);

    const auto elapsed_ms =
        std::chrono::duration<double, std::milli>{elapsed}.count();
    std::cout << "Wrote " << output_path.string() << " (" << image.width << "x"
              << image.height << ") in " << elapsed_ms << " ms\n";
    return 0;
}
