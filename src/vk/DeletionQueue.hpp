#pragma once

#include <cstddef>
#include <cstdint>
#include <functional>
#include <utility>
#include <vector>

namespace lg::vk {

class DeferredDeletionQueue {
  public:
    void retire(std::uint64_t submission_serial,
                std::function<void()> deletion);
    void collect(std::uint64_t completed_serial);

    [[nodiscard]] bool empty() const noexcept
    {
        return deletions_.empty();
    }
    [[nodiscard]] std::size_t size() const noexcept
    {
        return deletions_.size();
    }

  private:
    struct Entry {
        std::uint64_t submission_serial;
        std::function<void()> deletion;
    };
    std::vector<Entry> deletions_{};
};

inline void DeferredDeletionQueue::retire(std::uint64_t submission_serial,
                                          std::function<void()> deletion)
{
    deletions_.push_back({submission_serial, std::move(deletion)});
}

inline void DeferredDeletionQueue::collect(std::uint64_t completed_serial)
{
    for (auto index = deletions_.size(); index != 0; --index) {
        const auto entry =
            deletions_.begin() + static_cast<std::ptrdiff_t>(index - 1);
        if (entry->submission_serial <= completed_serial) {
            auto deletion = std::move(entry->deletion);
            deletions_.erase(entry);
            deletion();
        }
    }
}

} // namespace lg::vk
