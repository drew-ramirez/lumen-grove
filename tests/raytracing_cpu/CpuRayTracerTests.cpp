#include "raytracing_cpu/CpuRayTracer.hpp"

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <string>

namespace {

[[nodiscard]] bool different(lg::raycpu::Rgb lhs, lg::raycpu::Rgb rhs)
{
    return lhs.r != rhs.r || lhs.g != rhs.g || lhs.b != rhs.b;
}

} // namespace

TEST_CASE("CPU ray tracer renders deterministic analytic sphere images",
          "[raytracing-cpu][image]")
{
    const auto scene = lg::raycpu::make_default_sphere_scene();
    const auto first = lg::raycpu::render_analytic_scene(
        scene, lg::raycpu::CpuRenderSettings{.width = 24U, .height = 16U});
    const auto second = lg::raycpu::render_analytic_scene(
        scene, lg::raycpu::CpuRenderSettings{.width = 24U, .height = 16U});

    REQUIRE(first.width == 24U);
    REQUIRE(first.height == 16U);
    REQUIRE(first.pixels.size() == 384U);
    REQUIRE(first.pixels.size() == second.pixels.size());
    REQUIRE(std::equal(first.pixels.begin(),
                       first.pixels.end(),
                       second.pixels.begin(),
                       [](lg::raycpu::Rgb lhs, lg::raycpu::Rgb rhs) {
                           return lhs.r == rhs.r && lhs.g == rhs.g &&
                                  lhs.b == rhs.b;
                       }));
    REQUIRE(different(first.at(12U, 8U), first.at(0U, 0U)));
}

TEST_CASE("CPU ray tracer writes stable PPM output",
          "[raytracing-cpu][image][ppm]")
{
    const auto image = lg::raycpu::render_analytic_scene(
        lg::raycpu::make_default_sphere_scene(),
        lg::raycpu::CpuRenderSettings{.width = 4U, .height = 2U});

    const std::string ppm = lg::raycpu::to_ppm(image);

    REQUIRE(ppm.starts_with("P3\n4 2\n255\n"));
    REQUIRE(ppm.find("P3\n4 2\n255\n") == 0U);
    REQUIRE(ppm.find('\n', std::string{"P3\n4 2\n255\n"}.size()) !=
            std::string::npos);
    REQUIRE(ppm.back() == '\n');
}
