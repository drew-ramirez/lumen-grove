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

class InputTick {
  public:
    [[nodiscard]] bool is_key_down(Key key) const;
    [[nodiscard]] bool key_pressed(Key key) const;
    [[nodiscard]] bool key_released(Key key) const;
    [[nodiscard]] bool is_mouse_button_down(MouseButton button) const;
    [[nodiscard]] bool mouse_button_pressed(MouseButton button) const;
    [[nodiscard]] bool mouse_button_released(MouseButton button) const;
    [[nodiscard]] CursorDelta cursor_delta() const noexcept
    {
        return cursor_delta_;
    }
    [[nodiscard]] CursorDelta scroll_delta() const noexcept
    {
        return scroll_delta_;
    }
    [[nodiscard]] bool is_cursor_captured() const noexcept
    {
        return cursor_captured_;
    }

  private:
    friend class Input;

    struct Button {
        bool down{false};
        bool pressed{false};
        bool released{false};
    };

    std::array<Button, static_cast<std::size_t>(Key::count)> keys_{};
    std::array<Button, static_cast<std::size_t>(MouseButton::count)>
        mouse_buttons_{};
    CursorDelta cursor_delta_{};
    CursorDelta scroll_delta_{};
    bool cursor_captured_{false};
};

class Input {
  public:
    void set_key_down(Key key, bool is_down);
    [[nodiscard]] bool is_key_down(Key key) const;
    [[nodiscard]] bool key_pressed(Key key) const;

    void set_mouse_button_down(MouseButton button, bool is_down);
    [[nodiscard]] bool is_mouse_button_down(MouseButton button) const;

    void set_cursor_position(double x, double y);
    void add_scroll_delta(double x, double y) noexcept;
    [[nodiscard]] InputTick latch_tick() noexcept;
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
        return pending_.is_cursor_captured();
    }

  private:
    static void update_button(InputTick::Button& button, bool is_down) noexcept;

    InputTick pending_{};
    double cursor_x_{0.0};
    double cursor_y_{0.0};
    bool has_cursor_position_{false};
};

} // namespace lg
