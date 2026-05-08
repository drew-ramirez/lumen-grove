#include "app/Application.hpp"
#include "core/Logger.hpp"

#include <exception>
#include <span>
#include <vector>

int main(int argc, char** argv)
{
    try {
        const std::vector<const char*> args{argv, argv + argc};
        const auto config = lg::parse_arguments(args);
        return lg::Application{config}.run();
    } catch (const std::exception& error) {
        lg::initialize_logger();
        lg::log().critical("Fatal error: {}", error.what());
        return 1;
    }
}
