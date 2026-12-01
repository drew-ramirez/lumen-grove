#include "platform/SceneFileDialog.hpp"

#include <stdexcept>

#ifdef _WIN32
#define GLFW_EXPOSE_NATIVE_WIN32
#include <GLFW/glfw3.h>
#include <GLFW/glfw3native.h>

#include <commdlg.h>

#include <string>
#include <string_view>
#include <vector>
#endif

namespace lg {
#ifdef _WIN32
namespace {

constexpr std::wstring_view scene_suffix{L".lgscene.json"};
constexpr wchar_t scene_filter[]{L"Lumen Grove scenes (*.lgscene.json)\0"
                                 L"*.lgscene.json\0"};

bool has_scene_suffix(std::wstring_view filename)
{
    if (filename.size() < scene_suffix.size()) {
        return false;
    }
    const auto suffix = filename.substr(filename.size() - scene_suffix.size());
    const auto length = static_cast<int>(scene_suffix.size());
    return CompareStringOrdinal(
               suffix.data(), length, scene_suffix.data(), length, TRUE) ==
           CSTR_EQUAL;
}

std::wstring suggest_copy_name(const std::filesystem::path& source)
{
    auto name = source.filename().native();
    if (has_scene_suffix(name)) {
        name.resize(name.size() - scene_suffix.size());
    } else {
        name = source.stem().native();
    }
    if (name.empty()) {
        name = L"scene";
    }
    name += L"-copy";
    name += scene_suffix;
    return name;
}

} // namespace
#endif

std::optional<std::filesystem::path>
pick_scene_file(GLFWwindow* owner,
                SceneFileDialogMode mode,
                const std::filesystem::path& current_scene)
{
#ifdef _WIN32
    if (owner == nullptr) {
        throw std::invalid_argument(
            "A window is required to choose a scene file.");
    }

    const bool saving = mode == SceneFileDialogMode::save_copy;
    const auto suggested_name =
        saving ? suggest_copy_name(current_scene) : std::wstring{};
    std::vector<wchar_t> filename(suggested_name.begin(), suggested_name.end());
    filename.resize(32'768);
    const auto initial_directory = current_scene.parent_path();

    OPENFILENAMEW dialog{};
    dialog.lStructSize = sizeof(dialog);
    dialog.hwndOwner = glfwGetWin32Window(owner);
    dialog.lpstrFilter = scene_filter;
    dialog.nFilterIndex = 1;
    dialog.lpstrFile = filename.data();
    dialog.nMaxFile = static_cast<DWORD>(filename.size());
    dialog.lpstrInitialDir = saving || initial_directory.empty()
                                 ? nullptr
                                 : initial_directory.c_str();
    dialog.lpstrTitle = saving ? L"Save a scene copy" : L"Open a scene";
    if (mode == SceneFileDialogMode::choose_destination) {
        dialog.lpstrTitle = L"Choose an exit destination";
    }
    dialog.Flags = OFN_EXPLORER | OFN_NOCHANGEDIR | OFN_HIDEREADONLY |
                   OFN_PATHMUSTEXIST |
                   (saving ? OFN_NOTESTFILECREATE : OFN_FILEMUSTEXIST);

    const auto directory = std::filesystem::current_path();
    const auto selected =
        saving ? GetSaveFileNameW(&dialog) : GetOpenFileNameW(&dialog);
    const auto error = selected ? 0UL : CommDlgExtendedError();
    if (std::filesystem::current_path() != directory) {
        std::filesystem::current_path(directory);
    }
    if (!selected) {
        if (error == 0) {
            return std::nullopt;
        }
        throw std::runtime_error(
            "Could not open the file picker (Windows error " +
            std::to_string(error) + ").");
    }

    std::filesystem::path path{filename.data()};
    if (saving && !has_scene_suffix(path.filename().native())) {
        path += scene_suffix;
    }
    if (saving && std::filesystem::exists(path)) {
        throw std::runtime_error(
            "A file with that name already exists. Choose a different name.");
    }
    return path;
#else
    (void)owner;
    (void)mode;
    (void)current_scene;
    throw std::runtime_error("The scene file picker is available on Windows.");
#endif
}

} // namespace lg
