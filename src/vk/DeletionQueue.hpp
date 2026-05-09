#pragma once

#include <cstddef>
#include <functional>
#include <vector>

namespace lg::vk {

class DeletionQueue {
  public:
    void push(std::function<void()> deletion);
    void flush();

    [[nodiscard]] bool empty() const noexcept
    {
        return deletions_.empty();
    }
    [[nodiscard]] std::size_t size() const noexcept
    {
        return deletions_.size();
    }

  private:
    std::vector<std::function<void()>> deletions_{};
};

inline void DeletionQueue::push(std::function<void()> deletion)
{
    deletions_.push_back(std::move(deletion));
}

inline void DeletionQueue::flush()
{
    for (auto it = deletions_.rbegin(); it != deletions_.rend(); ++it) {
        (*it)();
    }
    deletions_.clear();
}

} // namespace lg::vk
