#pragma once

#include <array>
#include <cstddef>

namespace lg {

enum class Key : std::size_t {
    escape = 0,
    w,
    a,
    s,
    d,
    q,
    e,
    count,
};

enum class MouseButton : std::size_t {
    left = 0,
    right,
    count,
};

struct CursorDelta {
    double x{0.0};
    double y{0.0};
};

class Input {
  public:
    void set_key_down(Key key, bool is_down);
    [[nodiscard]] bool is_key_down(Key key) const;

    void set_mouse_button_down(MouseButton button, bool is_down);
    [[nodiscard]] bool is_mouse_button_down(MouseButton button) const;

    void set_cursor_position(double x, double y);
    [[nodiscard]] CursorDelta consume_cursor_delta() noexcept;
    [[nodiscard]] double cursor_x() const noexcept
    {
        return cursor_x_;
    }
    [[nodiscard]] double cursor_y() const noexcept
    {
        return cursor_y_;
    }

    void set_cursor_captured(bool is_captured) noexcept;
    [[nodiscard]] bool is_cursor_captured() const noexcept
    {
        return cursor_captured_;
    }

  private:
    std::array<bool, static_cast<std::size_t>(Key::count)> keys_{};
    std::array<bool, static_cast<std::size_t>(MouseButton::count)>
        mouse_buttons_{};
    double cursor_x_{0.0};
    double cursor_y_{0.0};
    double cursor_delta_x_{0.0};
    double cursor_delta_y_{0.0};
    bool has_cursor_position_{false};
    bool cursor_captured_{false};
};

} // namespace lg
