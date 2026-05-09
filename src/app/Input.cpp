#include "app/Input.hpp"

#include <array>
#include <cstddef>

namespace lg {

void Input::set_key_down(Key key, bool is_down)
{
    keys_.at(static_cast<std::size_t>(key)) = is_down;
}

bool Input::is_key_down(Key key) const
{
    return keys_.at(static_cast<std::size_t>(key));
}

void Input::set_mouse_button_down(MouseButton button, bool is_down)
{
    mouse_buttons_.at(static_cast<std::size_t>(button)) = is_down;
}

bool Input::is_mouse_button_down(MouseButton button) const
{
    return mouse_buttons_.at(static_cast<std::size_t>(button));
}

void Input::set_cursor_position(double x, double y)
{
    if (has_cursor_position_) {
        cursor_delta_x_ += x - cursor_x_;
        cursor_delta_y_ += y - cursor_y_;
    } else {
        has_cursor_position_ = true;
    }
    cursor_x_ = x;
    cursor_y_ = y;
}

CursorDelta Input::consume_cursor_delta() noexcept
{
    const CursorDelta delta{
        .x = cursor_delta_x_,
        .y = cursor_delta_y_,
    };
    cursor_delta_x_ = 0.0;
    cursor_delta_y_ = 0.0;
    return delta;
}

void Input::set_cursor_captured(bool is_captured) noexcept
{
    cursor_captured_ = is_captured;
    cursor_delta_x_ = 0.0;
    cursor_delta_y_ = 0.0;
    has_cursor_position_ = false;
}

} // namespace lg
