#include "core/Logger.hpp"

#include <spdlog/sinks/stdout_color_sinks.h>
#include <spdlog/spdlog.h>

#include <memory>

namespace lg {
namespace {

std::shared_ptr<spdlog::logger> g_logger;

} // namespace

void initialize_logger()
{
    if (g_logger) {
        return;
    }

    auto logger = spdlog::stdout_color_mt("lumen_grove");
    logger->set_pattern("[%H:%M:%S.%e] [%^%l%$] %v");
#if defined(NDEBUG)
    logger->set_level(spdlog::level::info);
#else
    logger->set_level(spdlog::level::debug);
#endif
    spdlog::set_default_logger(logger);
    g_logger = std::move(logger);
}

spdlog::logger& log()
{
    initialize_logger();
    return *g_logger;
}

} // namespace lg
