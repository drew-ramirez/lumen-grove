#include "vk/ShaderInterface.hpp"

#include <algorithm>
#include <cctype>
#include <fstream>
#include <optional>
#include <regex>
#include <sstream>
#include <stdexcept>
#include <unordered_map>

namespace lg::vk {
namespace {

struct MacroTable {
    std::unordered_map<std::string, std::uint32_t> values{};
};

[[nodiscard]] std::string read_text(const std::filesystem::path& path)
{
    std::ifstream file{path};
    if (!file) {
        throw std::runtime_error("Failed to read shader source: " +
                                 path.string());
    }

    std::ostringstream stream{};
    stream << file.rdbuf();
    return stream.str();
}

[[nodiscard]] std::string
load_with_includes(const std::filesystem::path& path,
                   const std::filesystem::path& include_root,
                   std::vector<std::filesystem::path>& stack)
{
    const auto normalized = std::filesystem::weakly_canonical(path);
    if (std::find(stack.begin(), stack.end(), normalized) != stack.end()) {
        throw std::runtime_error("Shader include cycle detected at: " +
                                 normalized.string());
    }

    stack.push_back(normalized);
    const auto source = read_text(path);
    std::ostringstream output{};
    std::istringstream lines{source};
    std::string line{};
    const std::regex include_pattern{
        R"regex(^\s*#include\s+"([^"]+)"\s*$)regex",
    };

    while (std::getline(lines, line)) {
        std::smatch match{};
        if (std::regex_match(line, match, include_pattern)) {
            const auto include_path = include_root / match[1].str();
            output << load_with_includes(include_path, include_root, stack);
        } else {
            output << line << '\n';
        }
    }

    stack.pop_back();
    return output.str();
}

[[nodiscard]] MacroTable parse_macros(std::string_view source)
{
    MacroTable table{};
    const std::regex define_pattern{
        R"(^\s*#define\s+([A-Za-z_][A-Za-z0-9_]*)\s+([0-9]+)\s*$)",
    };
    std::istringstream lines{std::string{source}};
    std::string line{};
    while (std::getline(lines, line)) {
        std::smatch match{};
        if (std::regex_match(line, match, define_pattern)) {
            table.values.emplace(
                match[1].str(),
                static_cast<std::uint32_t>(std::stoul(match[2].str())));
        }
    }
    return table;
}

[[nodiscard]] std::optional<std::uint32_t>
resolve_layout_value(std::string token, const MacroTable& macros)
{
    token.erase(std::remove_if(token.begin(),
                               token.end(),
                               [](unsigned char value) {
                                   return std::isspace(value) != 0;
                               }),
                token.end());
    if (token.empty()) {
        return std::nullopt;
    }
    if (std::all_of(token.begin(), token.end(), [](unsigned char value) {
            return std::isdigit(value) != 0;
        })) {
        return static_cast<std::uint32_t>(std::stoul(token));
    }

    if (const auto found = macros.values.find(token);
        found != macros.values.end()) {
        return found->second;
    }
    return std::nullopt;
}

[[nodiscard]] VkDescriptorType
shader_descriptor_type(std::string_view declaration)
{
    if (declaration.find("sampler") != std::string_view::npos) {
        return VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
    }
    return VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER;
}

[[nodiscard]] std::string uniform_name(std::string declaration)
{
    declaration.erase(std::remove(declaration.begin(), declaration.end(), '\n'),
                      declaration.end());
    const auto brace = declaration.find('{');
    if (brace != std::string::npos) {
        declaration = declaration.substr(0, brace);
    }
    const std::regex name_pattern{
        R"(\s*(?:readonly\s+|writeonly\s+)?([A-Za-z_][A-Za-z0-9_]*)\s+([A-Za-z_][A-Za-z0-9_]*)?\s*)",
    };
    std::smatch match{};
    if (std::regex_match(declaration, match, name_pattern)) {
        if (match[2].matched) {
            return match[2].str();
        }
        return match[1].str();
    }
    return declaration;
}

} // namespace

std::string
load_shader_source_with_includes(const std::filesystem::path& path,
                                 const std::filesystem::path& include_root)
{
    std::vector<std::filesystem::path> stack{};
    return load_with_includes(path, include_root, stack);
}

ShaderSourceScan scan_shader_source(const std::filesystem::path& path,
                                    VkShaderStageFlags stage,
                                    const std::filesystem::path& include_root)
{
    auto scan = scan_shader_source_text(
        load_shader_source_with_includes(path, include_root), stage);
    scan.source_path = path;
    return scan;
}

ShaderSourceScan scan_shader_source_text(std::string_view source,
                                         VkShaderStageFlags stage)
{
    const std::string text{source};
    const auto macros = parse_macros(text);
    ShaderSourceScan scan{
        .source_path = {},
        .stage = stage,
    };

    const std::regex descriptor_pattern{
        R"(layout\s*\(\s*set\s*=\s*([A-Za-z0-9_]+)\s*,\s*binding\s*=\s*([A-Za-z0-9_]+)\s*\)\s*uniform\s+([^;]+?)(?:;|\{))",
    };
    for (std::sregex_iterator it{text.begin(), text.end(), descriptor_pattern};
         it != std::sregex_iterator{};
         ++it) {
        const auto set = resolve_layout_value((*it)[1].str(), macros);
        const auto binding = resolve_layout_value((*it)[2].str(), macros);
        if (!set || !binding) {
            continue;
        }
        const auto declaration = (*it)[3].str();
        scan.descriptors.push_back(ScannedDescriptorBinding{
            .set = *set,
            .binding = *binding,
            .descriptor_type = shader_descriptor_type(declaration),
            .stages = stage,
            .name = uniform_name(declaration),
        });
    }

    const std::regex push_constant_pattern{
        R"(layout\s*\(\s*push_constant\s*\)\s*uniform\s+([A-Za-z_][A-Za-z0-9_]*))",
    };
    for (std::sregex_iterator it{
             text.begin(), text.end(), push_constant_pattern};
         it != std::sregex_iterator{};
         ++it) {
        scan.push_constants.push_back(ScannedPushConstant{
            .stages = stage,
            .name = (*it)[1].str(),
        });
    }

    const std::regex vertex_input_pattern{
        R"(layout\s*\(\s*location\s*=\s*([0-9]+)\s*\)\s*in\s+[A-Za-z0-9_]+\s+([A-Za-z_][A-Za-z0-9_]*))",
    };
    for (std::sregex_iterator it{
             text.begin(), text.end(), vertex_input_pattern};
         it != std::sregex_iterator{};
         ++it) {
        scan.vertex_inputs.push_back(ScannedVertexInput{
            .location = static_cast<std::uint32_t>(std::stoul((*it)[1].str())),
            .name = (*it)[2].str(),
        });
    }

    return scan;
}

} // namespace lg::vk