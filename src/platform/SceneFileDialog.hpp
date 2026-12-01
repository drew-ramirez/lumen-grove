#pragma once

#include <filesystem>
#include <optional>

struct GLFWwindow;

namespace lg {

enum class SceneFileDialogMode {
    open,
    save_copy,
};

[[nodiscard]] std::optional<std::filesystem::path>
pick_scene_file(GLFWwindow* owner,
                SceneFileDialogMode mode,
                const std::filesystem::path& current_scene = {});

} // namespace lg
