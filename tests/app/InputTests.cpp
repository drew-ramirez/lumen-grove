#include "app/Input.hpp"

#include <catch2/catch_test_macros.hpp>

TEST_CASE("Input tracks key and cursor state", "[app][input]")
{
    lg::Input input{};

    REQUIRE_FALSE(input.is_key_down(lg::Key::escape));

    input.set_key_down(lg::Key::escape, true);
    input.set_cursor_position(12.5, 24.25);

    REQUIRE(input.is_key_down(lg::Key::escape));
    REQUIRE(input.cursor_x() == 12.5);
    REQUIRE(input.cursor_y() == 24.25);

    input.set_key_down(lg::Key::escape, false);
    REQUIRE_FALSE(input.is_key_down(lg::Key::escape));
}
