#include "app/Input.hpp"

#include <cstddef>
#include <utility>

namespace lg {

bool InputTick::is_key_down(Key key) const
{
    return keys_.at(static_cast<std::size_t>(key)).down;
}

bool InputTick::key_pressed(Key key) const
{
    return keys_.at(static_cast<std::size_t>(key)).pressed;
}

bool InputTick::key_released(Key key) const
{
    return keys_.at(static_cast<std::size_t>(key)).released;
}

bool InputTick::is_mouse_button_down(MouseButton button) const
{
    return mouse_buttons_.at(static_cast<std::size_t>(button)).down;
}

bool InputTick::mouse_button_pressed(MouseButton button) const
{
    return mouse_buttons_.at(static_cast<std::size_t>(button)).pressed;
}

bool InputTick::mouse_button_released(MouseButton button) const
{
    return mouse_buttons_.at(static_cast<std::size_t>(button)).released;
}

void Input::update_button(InputTick::Button& button, bool is_down) noexcept
{
    if (button.down != is_down) {
        button.down = is_down;
        if (is_down) {
            button.pressed = true;
        } else {
            button.released = true;
        }
    }
}

void Input::set_key_down(Key key, bool is_down)
{
    update_button(pending_.keys_.at(static_cast<std::size_t>(key)), is_down);
}

bool Input::is_key_down(Key key) const
{
    return pending_.is_key_down(key);
}

bool Input::key_pressed(Key key) const
{
    return pending_.key_pressed(key);
}

void Input::set_mouse_button_down(MouseButton button, bool is_down)
{
    update_button(pending_.mouse_buttons_.at(static_cast<std::size_t>(button)),
                  is_down);
}

bool Input::is_mouse_button_down(MouseButton button) const
{
    return pending_.is_mouse_button_down(button);
}

void Input::set_cursor_position(double x, double y)
{
    if (has_cursor_position_) {
        pending_.cursor_delta_.x += x - cursor_x_;
        pending_.cursor_delta_.y += y - cursor_y_;
    } else {
        has_cursor_position_ = true;
    }
    cursor_x_ = x;
    cursor_y_ = y;
}

void Input::add_scroll_delta(double x, double y) noexcept
{
    pending_.scroll_delta_.x += x;
    pending_.scroll_delta_.y += y;
}

InputTick Input::latch_tick() noexcept
{
    const auto tick = pending_;
    for (auto& key : pending_.keys_) {
        key.pressed = false;
        key.released = false;
    }
    for (auto& button : pending_.mouse_buttons_) {
        button.pressed = false;
        button.released = false;
    }
    pending_.cursor_delta_ = {};
    pending_.scroll_delta_ = {};
    return tick;
}

CursorDelta Input::consume_cursor_delta() noexcept
{
    return std::exchange(pending_.cursor_delta_, CursorDelta{});
}

void Input::set_cursor_captured(bool is_captured) noexcept
{
    pending_.cursor_captured_ = is_captured;
    pending_.cursor_delta_ = {};
    has_cursor_position_ = false;
}

} // namespace lg
