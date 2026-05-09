#include "app/Input.hpp"

#include <catch2/catch_test_macros.hpp>

TEST_CASE("Input tracks key and cursor state", "[app][input]")
{
    lg::Input input{};

    REQUIRE_FALSE(input.is_key_down(lg::Key::escape));

    input.set_key_down(lg::Key::escape, true);
    input.set_key_down(lg::Key::w, true);
    input.set_mouse_button_down(lg::MouseButton::right, true);
    input.set_cursor_position(12.5, 24.25);
    input.set_cursor_position(15.0, 20.0);

    REQUIRE(input.is_key_down(lg::Key::escape));
    REQUIRE(input.is_key_down(lg::Key::w));
    REQUIRE(input.is_mouse_button_down(lg::MouseButton::right));
    REQUIRE(input.cursor_x() == 15.0);
    REQUIRE(input.cursor_y() == 20.0);

    const auto delta = input.consume_cursor_delta();
    REQUIRE(delta.x == 2.5);
    REQUIRE(delta.y == -4.25);
    REQUIRE(input.consume_cursor_delta().x == 0.0);

    input.set_cursor_captured(true);
    REQUIRE(input.is_cursor_captured());
    input.set_cursor_captured(false);
    REQUIRE_FALSE(input.is_cursor_captured());

    input.set_key_down(lg::Key::escape, false);
    input.set_key_down(lg::Key::w, false);
    input.set_mouse_button_down(lg::MouseButton::right, false);
    REQUIRE_FALSE(input.is_key_down(lg::Key::escape));
    REQUIRE_FALSE(input.is_key_down(lg::Key::w));
    REQUIRE_FALSE(input.is_mouse_button_down(lg::MouseButton::right));
}
