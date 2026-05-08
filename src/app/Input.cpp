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

void Input::set_cursor_position(double x, double y)
{
    cursor_x_ = x;
    cursor_y_ = y;
}

} // namespace lg
