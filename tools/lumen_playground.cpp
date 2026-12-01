#include "app/Application.hpp"
#include "core/Logger.hpp"
#include "playground/CpuRaytrace.hpp"

#include <cstddef>
#include <exception>
#include <iostream>
#include <span>
#include <string_view>

int main(int argc, char** argv)
{
    try {
        std::span<const char* const> arguments{argv,
                                               static_cast<std::size_t>(argc)};
        if (arguments.size() > 1) {
            const std::string_view command{arguments[1]};
            if (command == "--help") {
                std::cout
                    << "lumen_playground [viewer] [renderer options]\n"
                       "lumen_playground cpu-raytrace [--mesh] [output.ppm]\n"
                       "Press F7 in the viewer to open Playground.\n";
                return 0;
            }
            if (command == "cpu-raytrace") {
                return lg::playground::run_cpu_raytrace(arguments.subspan(2));
            }
            if (command == "viewer") {
                arguments = arguments.subspan(1);
            }
        }
        auto config = lg::parse_arguments(arguments);
        config.title = "Lumen Grove Playground";
        config.playground_ui = true;
        return lg::Application{config}.run();
    } catch (const std::exception& error) {
        lg::initialize_logger();
        lg::log().critical("Fatal error: {}", error.what());
        return 1;
    }
}
