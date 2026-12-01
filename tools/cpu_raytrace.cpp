#include "playground/CpuRaytrace.hpp"

#include <cstddef>
#include <span>

int main(int argc, char** argv)
{
    const std::span<const char* const> arguments{
        argv, static_cast<std::size_t>(argc)};
    return lg::playground::run_cpu_raytrace(
        arguments.empty() ? arguments : arguments.subspan(1));
}
