#include "app/Application.hpp"

#include <catch2/catch_test_macros.hpp>

#include <charconv>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <memory>
#include <string_view>

namespace {

std::uint32_t smoke_frame_count()
{
#ifdef _WIN32
    char* raw_value = nullptr;
    std::size_t value_size = 0;
    if (_dupenv_s(&raw_value, &value_size, "LG_WINDOWED_SMOKE_FRAMES") != 0) {
        return 1;
    }
    const std::unique_ptr<char, decltype(&std::free)> value{raw_value,
                                                            &std::free};
    if (value == nullptr || value_size == 0) {
        return 1;
    }
    const std::string_view text{value.get()};
#else
    const char* value = std::getenv("LG_WINDOWED_SMOKE_FRAMES");
    if (value == nullptr) {
        return 1;
    }
    const std::string_view text{value};
#endif

    std::uint32_t parsed = 0;
    const auto* first = text.data();
    const auto* last = first + text.size();
    const auto result = std::from_chars(first, last, parsed);
    return result.ec == std::errc{} && result.ptr == last && parsed > 0 ? parsed
                                                                        : 1;
}

} // namespace

TEST_CASE("Windowed renderer draws configured frames without validation",
          "[.][graphics][smoke]")
{
    lg::ApplicationConfig config{};
    config.validation_enabled = false;
    config.max_frames = smoke_frame_count();

    REQUIRE(lg::Application{config}.run() == 0);
}

TEST_CASE("Windowed renderer draws configured frames with validation",
          "[.][graphics][validation]")
{
    lg::ApplicationConfig config{};
    config.validation_enabled = true;
    config.max_frames = smoke_frame_count();

    REQUIRE(lg::Application{config}.run() == 0);
}
