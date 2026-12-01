#include "audio/AudioWorld.hpp"
#include "scene/Scene.hpp"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <stdexcept>
#include <string>
#include <utility>

namespace {

constexpr std::uint32_t wav_frames = 256;

void write_little_endian(std::ostream& stream, std::uint32_t value, int bytes)
{
    for (int index = 0; index < bytes; ++index) {
        stream.put(static_cast<char>(value & 0xffU));
        value >>= 8;
    }
}

class TestClip {
  public:
    TestClip()
    {
        const auto root = std::filesystem::temp_directory_path();
        const auto time =
            std::chrono::steady_clock::now().time_since_epoch().count();
        for (int attempt = 0; attempt < 100; ++attempt) {
            directory = root / ("lumen-grove-audio-" + std::to_string(time) +
                                "-" + std::to_string(attempt));
            if (std::filesystem::create_directory(directory)) {
                return;
            }
        }
        throw std::runtime_error(
            "Could not allocate a temporary audio test directory");
    }

    ~TestClip()
    {
        std::error_code error;
        std::filesystem::remove(directory / name, error);
        std::filesystem::remove(directory, error);
    }

    void write_pcm() const
    {
        std::ofstream wav(directory / name, std::ios::binary);
        constexpr std::uint32_t data_size = wav_frames * 2U;
        wav << "RIFF";
        write_little_endian(wav, data_size + 36U, 4);
        wav << "WAVEfmt ";
        write_little_endian(wav, 16, 4);
        write_little_endian(wav, 1, 2);
        write_little_endian(wav, 1, 2);
        write_little_endian(wav, 48'000, 4);
        write_little_endian(wav, 96'000, 4);
        write_little_endian(wav, 2, 2);
        write_little_endian(wav, 16, 2);
        wav << "data";
        write_little_endian(wav, data_size, 4);
        for (std::uint32_t frame = 0; frame < wav_frames; ++frame) {
            write_little_endian(wav, 16'384, 2);
        }
        wav.close();
        REQUIRE(wav.good());
    }

    std::filesystem::path directory;
    const std::filesystem::path name{u8"clip_\u9234.wav"};
};

lg::scene::EntityId add_voice(lg::scene::SceneWorld& scene,
                              lg::scene::AudioComponent component)
{
    lg::scene::Renderable renderable{};
    renderable.gameplay.audio = std::move(component);
    return scene.add(std::move(renderable));
}

} // namespace

TEST_CASE(
    "Offline audio mixes autoplay gain and loops from a scene-relative clip",
    "[audio]")
{
    const TestClip clip;
    clip.write_pcm();
    lg::scene::SceneWorld scene;
    add_voice(scene,
              {.clip = clip.name,
               .gain = 0.5F,
               .pitch = 1.0F,
               .looping = true,
               .play_on_start = true,
               .spatial = false});
    add_voice(scene, {.clip = clip.name, .spatial = false});

    lg::audio::AudioWorld audio{scene, clip.directory / "scene.json", false};
    REQUIRE(audio.voice_count() == 2);
    std::array<float, wav_frames * 4U> pcm{};
    pcm.fill(1.0F);
    REQUIRE(audio.mix_offline(pcm) == 0);
    REQUIRE(
        std::ranges::all_of(pcm, [](float value) { return value == 0.0F; }));

    audio.start();
    audio.start();
    REQUIRE(audio.mix_offline(pcm) == pcm.size() / 2U);
    REQUIRE(pcm[64] == Catch::Approx(0.25F).margin(0.01F));
    REQUIRE(pcm[65] == Catch::Approx(0.25F).margin(0.01F));
    REQUIRE(pcm[pcm.size() - 2] == Catch::Approx(0.25F).margin(0.01F));
    REQUIRE(pcm.back() == Catch::Approx(0.25F).margin(0.01F));

    audio.stop();
    audio.stop();
    REQUIRE(audio.mix_offline(pcm) == 0);
    REQUIRE(
        std::ranges::all_of(pcm, [](float value) { return value == 0.0F; }));
    audio.start();
    REQUIRE(audio.mix_offline(pcm) == pcm.size() / 2U);
    REQUIRE(pcm[64] == Catch::Approx(0.25F).margin(0.01F));
}

TEST_CASE("Audio skips missing clips", "[audio]")
{
    const TestClip clip;
    lg::scene::SceneWorld scene;
    add_voice(scene, {.clip = clip.name, .play_on_start = true});

    lg::audio::AudioWorld audio{scene, clip.directory / "scene.json", false};
    REQUIRE(audio.voice_count() == 0);
    audio.start();
    std::array<float, 2> pcm{1.0F, 1.0F};
    REQUIRE(audio.mix_offline(pcm) == 0);
    REQUIRE(pcm == std::array<float, 2>{});
}

TEST_CASE("A scene emitter starts only when triggered and can play again",
          "[audio]")
{
    const TestClip clip;
    clip.write_pcm();
    lg::scene::SceneWorld scene;
    const auto emitter =
        add_voice(scene, {.clip = clip.name, .spatial = false});
    lg::audio::AudioWorld audio{scene, clip.directory / "scene.json", false};
    std::array<float, wav_frames * 4U> pcm{};

    REQUIRE_FALSE(audio.play(emitter));
    audio.start();
    REQUIRE_FALSE(audio.play({}));
    REQUIRE(audio.mix_offline(pcm) == pcm.size() / 2U);
    REQUIRE(pcm[64] == 0.0F);

    for (int entry = 0; entry < 2; ++entry) {
        REQUIRE(audio.play(emitter));
        REQUIRE(audio.mix_offline(pcm) == pcm.size() / 2U);
        REQUIRE(pcm[64] == Catch::Approx(0.5F).margin(0.01F));
        REQUIRE(pcm.back() == 0.0F);
    }
}

TEST_CASE("Audio pitch changes the playback duration", "[audio]")
{
    const TestClip clip;
    clip.write_pcm();
    lg::scene::SceneWorld scene;
    add_voice(scene,
              {.clip = clip.name,
               .pitch = 2.0F,
               .play_on_start = true,
               .spatial = false});

    lg::audio::AudioWorld audio{scene, clip.directory / "scene.json", false};
    audio.start();
    std::array<float, wav_frames * 2U> pcm{};
    REQUIRE(audio.mix_offline(pcm) == pcm.size() / 2U);
    REQUIRE(pcm[64] == Catch::Approx(0.5F).margin(0.01F));
    REQUIRE(pcm[400] == 0.0F);
}

TEST_CASE("Spatial audio follows the right-handed listener orientation",
          "[audio]")
{
    const TestClip clip;
    clip.write_pcm();
    lg::scene::SceneWorld scene;
    add_voice(scene,
              {.clip = clip.name, .looping = true, .play_on_start = true});

    lg::audio::AudioWorld audio{scene, clip.directory / "scene.json", false};
    std::array transforms{glm::mat4{1.0F}};
    transforms.front()[3].x = 2.0F;
    audio.update(transforms,
                 {0.0F, 0.0F, 0.0F},
                 {0.0F, 0.0F, -1.0F},
                 {0.0F, 1.0F, 0.0F});
    audio.start();
    std::array<float, 1024> pcm{};
    REQUIRE(audio.mix_offline(pcm) == pcm.size() / 2U);
    REQUIRE(pcm.back() > pcm[pcm.size() - 2]);

    audio.update(
        transforms, {0.0F, 0.0F, 0.0F}, {0.0F, 0.0F, 1.0F}, {0.0F, 1.0F, 0.0F});
    REQUIRE(audio.mix_offline(pcm) == pcm.size() / 2U);
    REQUIRE(pcm[pcm.size() - 2] > pcm.back());
}
