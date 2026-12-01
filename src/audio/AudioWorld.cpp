#include "audio/AudioWorld.hpp"

#include "core/Logger.hpp"
#include "core/PathText.hpp"
#include "scene/Scene.hpp"

#include <algorithm>
#include <memory>
#include <utility>
#include <vector>

#define MINIAUDIO_IMPLEMENTATION
#include <miniaudio.h>

namespace lg::audio {
namespace {

constexpr std::size_t max_voices = 64;
constexpr ma_uint32 offline_sample_rate = 48'000;
constexpr ma_uint32 channels = 2;

} // namespace

struct AudioWorld::Impl {
    struct Voice {
        ma_sound sound{};
        scene::EntityId entity{};
        std::size_t renderable_index{};
        bool play_on_start{};
        bool initialized{};

        ~Voice()
        {
            if (initialized) {
                ma_sound_uninit(&sound);
            }
        }
    };

    ~Impl()
    {
        if (running && use_device) {
            ma_engine_stop(&engine);
        }
        voices.clear();
        if (initialized) {
            ma_engine_uninit(&engine);
        }
    }

    ma_engine engine{};
    std::vector<std::unique_ptr<Voice>> voices;
    bool use_device{};
    bool initialized{};
    bool running{};
};

AudioWorld::AudioWorld() noexcept = default;

AudioWorld::AudioWorld(const scene::SceneWorld& scene,
                       const std::filesystem::path& scene_file,
                       bool use_device)
{
    const auto renderables = scene.renderables();
    if (std::ranges::none_of(renderables, [](const auto& renderable) {
            return renderable.gameplay.audio.has_value();
        })) {
        return;
    }

    auto world = std::make_unique<Impl>();
    world->use_device = use_device;
    auto config = ma_engine_config_init();
    config.noAutoStart = MA_TRUE;
    config.listenerCount = 1;
    config.channels = channels;
    if (!use_device) {
        config.noDevice = MA_TRUE;
        config.sampleRate = offline_sample_rate;
    }

    const auto engine_result = ma_engine_init(&config, &world->engine);
    if (engine_result != MA_SUCCESS) {
        log().warn("Could not initialize audio: {}",
                   ma_result_description(engine_result));
        return;
    }
    world->initialized = true;

    const auto scene_directory = scene_file.parent_path();
    for (std::size_t i = 0; i < renderables.size(); ++i) {
        const auto& component = renderables[i].gameplay.audio;
        if (!component) {
            continue;
        }
        if (world->voices.size() == max_voices) {
            log().warn("Reached the audio voice limit of {}", max_voices);
            break;
        }

        auto voice = std::make_unique<Impl::Voice>();
        const auto clip_path = scene_directory / component->clip;
        ma_uint32 flags = MA_SOUND_FLAG_DECODE;
        if (!component->spatial) {
            flags |= MA_SOUND_FLAG_NO_SPATIALIZATION;
        }
#ifdef _WIN32
        const auto result = ma_sound_init_from_file_w(&world->engine,
                                                      clip_path.c_str(),
                                                      flags,
                                                      nullptr,
                                                      nullptr,
                                                      &voice->sound);
#else
        const auto result = ma_sound_init_from_file(&world->engine,
                                                    clip_path.c_str(),
                                                    flags,
                                                    nullptr,
                                                    nullptr,
                                                    &voice->sound);
#endif
        if (result != MA_SUCCESS) {
            log().warn("Could not load audio clip '{}': {}",
                       path_utf8(clip_path),
                       ma_result_description(result));
            continue;
        }

        voice->initialized = true;
        voice->entity = renderables[i].id;
        voice->renderable_index = i;
        voice->play_on_start = component->play_on_start;
        ma_sound_set_volume(&voice->sound, component->gain);
        ma_sound_set_pitch(&voice->sound, component->pitch);
        ma_sound_set_looping(&voice->sound, component->looping);
        world->voices.push_back(std::move(voice));
    }

    if (!world->voices.empty()) {
        impl_ = std::move(world);
    }
}

AudioWorld::~AudioWorld() = default;
AudioWorld::AudioWorld(AudioWorld&&) noexcept = default;
AudioWorld& AudioWorld::operator=(AudioWorld&&) noexcept = default;

void AudioWorld::start() noexcept
{
    if (!impl_ || impl_->running) {
        return;
    }
    if (impl_->use_device) {
        const auto result = ma_engine_start(&impl_->engine);
        if (result != MA_SUCCESS) {
            try {
                log().warn("Could not start audio playback: {}",
                           ma_result_description(result));
            } catch (...) {
            }
            return;
        }
    }

    for (const auto& voice : impl_->voices) {
        if (voice->play_on_start) {
            ma_sound_start(&voice->sound);
        }
    }
    impl_->running = true;
}

void AudioWorld::stop() noexcept
{
    if (!impl_ || !impl_->running) {
        return;
    }
    if (impl_->use_device) {
        ma_engine_stop(&impl_->engine);
    }
    for (const auto& voice : impl_->voices) {
        ma_sound_stop(&voice->sound);
        ma_sound_seek_to_pcm_frame(&voice->sound, 0);
    }
    impl_->running = false;
}

void AudioWorld::update(std::span<const glm::mat4> world_matrices,
                        glm::vec3 listener_position,
                        glm::vec3 listener_forward,
                        glm::vec3 listener_up) noexcept
{
    if (!impl_) {
        return;
    }

    auto& engine = impl_->engine;
    ma_engine_listener_set_position(&engine,
                                    0,
                                    listener_position.x,
                                    listener_position.y,
                                    listener_position.z);
    ma_engine_listener_set_direction(
        &engine, 0, listener_forward.x, listener_forward.y, listener_forward.z);
    ma_engine_listener_set_world_up(
        &engine, 0, listener_up.x, listener_up.y, listener_up.z);

    for (const auto& voice : impl_->voices) {
        if (voice->renderable_index < world_matrices.size()) {
            const auto position = world_matrices[voice->renderable_index][3];
            ma_sound_set_position(
                &voice->sound, position.x, position.y, position.z);
        }
    }
}

bool AudioWorld::play(scene::EntityId entity) noexcept
{
    if (!impl_ || !impl_->running) {
        return false;
    }
    const auto voice = std::ranges::find(
        impl_->voices, entity, [](const auto& entry) { return entry->entity; });
    if (voice == impl_->voices.end()) {
        return false;
    }
    auto* sound = &(*voice)->sound;
    return ma_sound_stop(sound) == MA_SUCCESS &&
           ma_sound_seek_to_pcm_frame(sound, 0) == MA_SUCCESS &&
           ma_sound_start(sound) == MA_SUCCESS;
}

std::size_t AudioWorld::voice_count() const noexcept
{
    return impl_ ? impl_->voices.size() : 0;
}

std::size_t
AudioWorld::mix_offline(std::span<float> interleaved_stereo) noexcept
{
    std::ranges::fill(interleaved_stereo, 0.0F);
    if (!impl_ || impl_->use_device || !impl_->running ||
        interleaved_stereo.empty() ||
        interleaved_stereo.size() % channels != 0) {
        return 0;
    }

    ma_uint64 frames_read{};
    ma_engine_read_pcm_frames(&impl_->engine,
                              interleaved_stereo.data(),
                              interleaved_stereo.size() / channels,
                              &frames_read);
    return static_cast<std::size_t>(frames_read);
}

} // namespace lg::audio
