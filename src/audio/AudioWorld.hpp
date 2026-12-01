#pragma once

#include "scene/Components.hpp"

#include <cstddef>
#include <filesystem>
#include <memory>
#include <span>

#include <glm/mat4x4.hpp>
#include <glm/vec3.hpp>

namespace lg::scene {
class SceneWorld;
}

namespace lg::audio {

class AudioWorld {
  public:
    AudioWorld() noexcept;
    AudioWorld(const scene::SceneWorld& scene,
               const std::filesystem::path& scene_file,
               bool use_device = true);
    ~AudioWorld();
    AudioWorld(AudioWorld&&) noexcept;
    AudioWorld& operator=(AudioWorld&&) noexcept;
    AudioWorld(const AudioWorld&) = delete;
    AudioWorld& operator=(const AudioWorld&) = delete;

    void start() noexcept;
    void stop() noexcept;
    [[nodiscard]] bool play(scene::EntityId entity) noexcept;
    void update(std::span<const glm::mat4> world_matrices,
                glm::vec3 listener_position,
                glm::vec3 listener_forward,
                glm::vec3 listener_up) noexcept;

    [[nodiscard]] std::size_t voice_count() const noexcept;
    // Mix interleaved stereo PCM at 48 kHz and return the number of frames.
    [[nodiscard]] std::size_t
    mix_offline(std::span<float> interleaved_stereo) noexcept;

  private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

} // namespace lg::audio
