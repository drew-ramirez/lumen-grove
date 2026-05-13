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
descriptor_type_for_uniform(std::string_view declaration)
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

[[nodiscard]] std::string descriptor_key(std::uint32_t set,
                                         std::uint32_t binding)
{
    return std::to_string(set) + ":" + std::to_string(binding);
}

[[nodiscard]] const ScannedDescriptorBinding*
find_descriptor(std::span<const ScannedDescriptorBinding> descriptors,
                const ShaderDescriptorBindingSpec& expected)
{
    const auto found = std::find_if(
        descriptors.begin(), descriptors.end(), [&expected](const auto& item) {
            return item.set == expected.set && item.binding == expected.binding;
        });
    return found == descriptors.end() ? nullptr : &*found;
}

[[nodiscard]] const ScannedPushConstant*
find_push_constant(std::span<const ScannedPushConstant> push_constants,
                   const ShaderPushConstantSpec& expected)
{
    const auto found = std::find_if(
        push_constants.begin(),
        push_constants.end(),
        [&expected](const auto& item) { return item.name == expected.name; });
    return found == push_constants.end() ? nullptr : &*found;
}

[[nodiscard]] const ScannedVertexInput*
find_vertex_input(std::span<const ScannedVertexInput> inputs,
                  const ShaderVertexInputSpec& expected)
{
    const auto found = std::find_if(
        inputs.begin(), inputs.end(), [&expected](const auto& item) {
            return item.location == expected.location;
        });
    return found == inputs.end() ? nullptr : &*found;
}

[[nodiscard]] std::vector<ScannedDescriptorBinding>
merge_descriptors(std::span<const ShaderSourceScan> scans)
{
    std::vector<ScannedDescriptorBinding> merged{};
    for (const auto& scan : scans) {
        for (const auto& descriptor : scan.descriptors) {
            const auto found = std::find_if(
                merged.begin(), merged.end(), [&descriptor](const auto& item) {
                    return item.set == descriptor.set &&
                           item.binding == descriptor.binding;
                });
            if (found == merged.end()) {
                merged.push_back(descriptor);
            } else {
                found->stages |= descriptor.stages;
                if (found->descriptor_type != descriptor.descriptor_type) {
                    found->descriptor_type = VK_DESCRIPTOR_TYPE_MAX_ENUM;
                }
            }
        }
    }
    return merged;
}

[[nodiscard]] std::vector<ScannedPushConstant>
merge_push_constants(std::span<const ShaderSourceScan> scans)
{
    std::vector<ScannedPushConstant> merged{};
    for (const auto& scan : scans) {
        for (const auto& push_constant : scan.push_constants) {
            const auto found =
                std::find_if(merged.begin(),
                             merged.end(),
                             [&push_constant](const auto& item) {
                                 return item.name == push_constant.name;
                             });
            if (found == merged.end()) {
                merged.push_back(push_constant);
            } else {
                found->stages |= push_constant.stages;
            }
        }
    }
    return merged;
}

[[nodiscard]] std::vector<ScannedVertexInput>
merge_vertex_inputs(std::span<const ShaderSourceScan> scans)
{
    std::vector<ScannedVertexInput> merged{};
    for (const auto& scan : scans) {
        merged.insert(
            merged.end(), scan.vertex_inputs.begin(), scan.vertex_inputs.end());
    }
    return merged;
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
            .descriptor_type = descriptor_type_for_uniform(declaration),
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

std::vector<std::string>
validate_shader_interface(const ShaderInterfaceSpec& spec,
                          std::span<const ShaderSourceScan> scans)
{
    std::vector<std::string> diagnostics{};
    const auto descriptors = merge_descriptors(scans);
    const auto push_constants = merge_push_constants(scans);
    const auto vertex_inputs = merge_vertex_inputs(scans);

    for (const auto& expected : spec.descriptors) {
        const auto* observed = find_descriptor(descriptors, expected);
        if (observed == nullptr) {
            diagnostics.push_back(
                spec.name + " missing descriptor '" + expected.name +
                "' at set " + descriptor_key(expected.set, expected.binding));
            continue;
        }
        if (observed->descriptor_type != expected.descriptor_type) {
            diagnostics.push_back(spec.name + " descriptor '" + expected.name +
                                  "' has wrong descriptor type.");
        }
        if (observed->stages != expected.stages) {
            diagnostics.push_back(spec.name + " descriptor '" + expected.name +
                                  "' has wrong shader stage visibility.");
        }
    }

    for (const auto& observed : descriptors) {
        const auto found =
            std::find_if(spec.descriptors.begin(),
                         spec.descriptors.end(),
                         [&observed](const auto& expected) {
                             return expected.set == observed.set &&
                                    expected.binding == observed.binding;
                         });
        if (found == spec.descriptors.end()) {
            diagnostics.push_back(
                spec.name + " has unexpected descriptor '" + observed.name +
                "' at set " + descriptor_key(observed.set, observed.binding));
        }
    }

    for (const auto& expected : spec.push_constants) {
        const auto* observed = find_push_constant(push_constants, expected);
        if (observed == nullptr) {
            diagnostics.push_back(spec.name + " missing push constant '" +
                                  expected.name + "'.");
            continue;
        }
        if (observed->stages != expected.stages) {
            diagnostics.push_back(spec.name + " push constant '" +
                                  expected.name +
                                  "' has wrong shader stage visibility.");
        }
    }

    for (const auto& expected : spec.vertex_inputs) {
        if (find_vertex_input(vertex_inputs, expected) == nullptr) {
            diagnostics.push_back(spec.name +
                                  " missing vertex input location " +
                                  std::to_string(expected.location) + " ('" +
                                  expected.name + "').");
        }
    }

    return diagnostics;
}

std::vector<std::string>
validate_shader_sources(const ShaderInterfaceSpec& spec,
                        std::span<const std::filesystem::path> sources,
                        const std::filesystem::path& include_root)
{
    std::vector<ShaderSourceScan> scans{};
    scans.reserve(sources.size());
    for (const auto& source : sources) {
        const auto extension = source.extension().string();
        const VkShaderStageFlags stage = extension == ".vert"
                                             ? VK_SHADER_STAGE_VERTEX_BIT
                                             : VK_SHADER_STAGE_FRAGMENT_BIT;
        scans.push_back(scan_shader_source(source, stage, include_root));
    }
    return validate_shader_interface(spec, scans);
}

void require_shader_sources(const ShaderInterfaceSpec& spec,
                            std::span<const std::filesystem::path> sources,
                            const std::filesystem::path& include_root)
{
    const auto diagnostics =
        validate_shader_sources(spec, sources, include_root);
    if (!diagnostics.empty()) {
        throw std::runtime_error("Shader interface validation failed: " +
                                 diagnostics.front());
    }
}


} // namespace lg::vk
