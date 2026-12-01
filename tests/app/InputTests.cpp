#include "app/Input.hpp"
#include "app/Time.hpp"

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

TEST_CASE("Fixed input keeps complete taps until a simulation tick",
          "[app][input]")
{
    lg::Input input{};
    lg::FixedStepClock clock{};
    constexpr auto timestep = lg::FixedStepClock::timestep_seconds;

    input.set_key_down(lg::Key::w, true);
    input.set_mouse_button_down(lg::MouseButton::left, true);
    REQUIRE(clock.advance(0.25 * timestep).steps == 0);

    input.set_key_down(lg::Key::w, false);
    input.set_mouse_button_down(lg::MouseButton::left, false);
    input.set_key_down(lg::Key::a, true);
    REQUIRE(clock.advance(1.75 * timestep).steps == 2);

    const auto first = input.latch_tick();
    REQUIRE_FALSE(first.is_key_down(lg::Key::w));
    REQUIRE(first.key_pressed(lg::Key::w));
    REQUIRE(first.key_released(lg::Key::w));
    REQUIRE(first.is_key_down(lg::Key::a));
    REQUIRE(first.key_pressed(lg::Key::a));
    REQUIRE_FALSE(first.is_mouse_button_down(lg::MouseButton::left));
    REQUIRE(first.mouse_button_pressed(lg::MouseButton::left));
    REQUIRE(first.mouse_button_released(lg::MouseButton::left));

    input.set_key_down(lg::Key::a, true);
    const auto second = input.latch_tick();
    REQUIRE(second.is_key_down(lg::Key::a));
    REQUIRE_FALSE(second.key_pressed(lg::Key::a));
    REQUIRE_FALSE(second.key_pressed(lg::Key::w));
    REQUIRE_FALSE(second.key_released(lg::Key::w));
    REQUIRE_FALSE(second.mouse_button_pressed(lg::MouseButton::left));
    REQUIRE_FALSE(second.mouse_button_released(lg::MouseButton::left));
}

TEST_CASE("Fixed input consumes accumulated cursor and scroll motion once",
          "[app][input]")
{
    lg::Input input{};
    input.set_cursor_position(200.0, 200.0);
    input.set_cursor_captured(true);
    input.set_cursor_position(5.0, 10.0);
    input.set_cursor_position(7.0, 8.0);
    input.set_cursor_position(10.0, 6.0);
    input.add_scroll_delta(1.0, -2.0);
    input.add_scroll_delta(-0.5, 1.0);

    const auto first = input.latch_tick();
    REQUIRE(first.is_cursor_captured());
    REQUIRE(first.cursor_delta().x == 5.0);
    REQUIRE(first.cursor_delta().y == -4.0);
    REQUIRE(first.scroll_delta().x == 0.5);
    REQUIRE(first.scroll_delta().y == -1.0);

    const auto second = input.latch_tick();
    REQUIRE(second.is_cursor_captured());
    REQUIRE(second.cursor_delta().x == 0.0);
    REQUIRE(second.cursor_delta().y == 0.0);
    REQUIRE(second.scroll_delta().x == 0.0);
    REQUIRE(second.scroll_delta().y == 0.0);
}
