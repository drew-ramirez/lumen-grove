#pragma once

#include <spdlog/logger.h>

#include <memory>

namespace lg {

void initialize_logger();
spdlog::logger& log();

} // namespace lg
