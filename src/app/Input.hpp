#pragma once

#include <array>
#include <cstddef>

namespace lg {

enum class Key : std::size_t {
    escape = 0,
    count,
};

class Input {
  public:
    void set_key_down(Key key, bool is_down);
    [[nodiscard]] bool is_key_down(Key key) const;

    void set_cursor_position(double x, double y);
    [[nodiscard]] double cursor_x() const noexcept
    {
        return cursor_x_;
    }
    [[nodiscard]] double cursor_y() const noexcept
    {
        return cursor_y_;
    }

  private:
    std::array<bool, static_cast<std::size_t>(Key::count)> keys_{};
    double cursor_x_{0.0};
    double cursor_y_{0.0};
};

} // namespace lg
