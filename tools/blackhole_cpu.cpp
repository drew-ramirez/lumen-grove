#include "spacetime/BlackHoleCpuTracer.hpp"

#include <filesystem>
#include <iostream>

int main(int argc, char** argv)
{
    const std::filesystem::path output =
        argc > 1 ? std::filesystem::path{argv[1]} : "blackhole_cpu.ppm";
    const auto image = lg::spacetime::render_black_hole_cpu_reference(
        160U, 90U, lg::spacetime::SchwarzschildSettings{});
    lg::spacetime::write_ppm(image, output);
    std::cout << "Wrote " << output.string() << '\n';
    return 0;
}
