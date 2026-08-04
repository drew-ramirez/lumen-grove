#include "vk/ShaderInterface.hpp"

#include "render/DescriptorModel.hpp"

#include <algorithm>
#include <cctype>
#include <fstream>
#include <optional>
#include <regex>
#include <sstream>
#include <stdexcept>
#include <unordered_map>
#include <utility>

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
descriptor_type_for_declaration(std::string_view qualifier,
                                std::string_view declaration)
{
    if (qualifier == "buffer") {
        return VK_DESCRIPTOR_TYPE_STORAGE_BUFFER;
    }
    if (declaration.find("image") != std::string_view::npos) {
        return VK_DESCRIPTOR_TYPE_STORAGE_IMAGE;
    }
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

[[nodiscard]] std::optional<std::uint32_t> layout_assignment(
    std::string_view layout, std::string_view name, const MacroTable& macros)
{
    const std::regex assignment_pattern{
        std::string{name} + R"(\s*=\s*([A-Za-z0-9_]+))",
    };
    const std::string text{layout};
    std::smatch match{};
    if (!std::regex_search(text, match, assignment_pattern)) {
        return std::nullopt;
    }
    return resolve_layout_value(match[1].str(), macros);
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
        R"(layout\s*\(([^)]*)\)\s*(?:(?:readonly|writeonly|coherent|restrict|volatile)\s+)*(uniform|buffer)\s+([^;{]+?)(?:;|\{))",
    };
    for (std::sregex_iterator it{text.begin(), text.end(), descriptor_pattern};
         it != std::sregex_iterator{};
         ++it) {
        const auto layout = (*it)[1].str();
        const auto qualifier = (*it)[2].str();
        const auto set = layout_assignment(layout, "set", macros);
        const auto binding = layout_assignment(layout, "binding", macros);
        if (!set || !binding) {
            continue;
        }
        const auto declaration = (*it)[3].str();
        scan.descriptors.push_back(ScannedDescriptorBinding{
            .set = *set,
            .binding = *binding,
            .descriptor_type =
                descriptor_type_for_declaration(qualifier, declaration),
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
        VkShaderStageFlags stage = VK_SHADER_STAGE_FRAGMENT_BIT;
        if (extension == ".vert") {
            stage = VK_SHADER_STAGE_VERTEX_BIT;
        } else if (extension == ".comp") {
            stage = VK_SHADER_STAGE_COMPUTE_BIT;
        }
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

ShaderInterfaceSpec make_textured_mesh_shader_spec()
{
    using namespace lg::render;
    return ShaderInterfaceSpec{
        .name = "textured mesh",
        .descriptors =
            {
                {descriptor_sets::global,
                 descriptor_bindings::camera,
                 VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER,
                 VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT,
                 "camera"},
                {descriptor_sets::global,
                 descriptor_bindings::lighting,
                 VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER,
                 VK_SHADER_STAGE_FRAGMENT_BIT,
                 "lighting"},
                {descriptor_sets::global,
                 descriptor_bindings::shadow_data,
                 VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER,
                 VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT,
                 "shadow_data"},
                {descriptor_sets::global,
                 descriptor_bindings::shadow_map,
                 VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,
                 VK_SHADER_STAGE_FRAGMENT_BIT,
                 "shadow_map"},
                {descriptor_sets::material,
                 descriptor_bindings::material_data,
                 VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER,
                 VK_SHADER_STAGE_FRAGMENT_BIT,
                 "material_data"},
                {descriptor_sets::material,
                 descriptor_bindings::base_color_texture,
                 VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,
                 VK_SHADER_STAGE_FRAGMENT_BIT,
                 "base_color_texture"},
                {descriptor_sets::material,
                 descriptor_bindings::normal_texture,
                 VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,
                 VK_SHADER_STAGE_FRAGMENT_BIT,
                 "normal_texture"},
                {descriptor_sets::material,
                 descriptor_bindings::irradiance_map,
                 VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,
                 VK_SHADER_STAGE_FRAGMENT_BIT,
                 "irradiance_map"},
                {descriptor_sets::material,
                 descriptor_bindings::prefiltered_environment,
                 VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,
                 VK_SHADER_STAGE_FRAGMENT_BIT,
                 "prefiltered_environment"},
                {descriptor_sets::material,
                 descriptor_bindings::brdf_lut,
                 VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,
                 VK_SHADER_STAGE_FRAGMENT_BIT,
                 "brdf_lut"},
                {descriptor_sets::material,
                 descriptor_bindings::metallic_roughness_texture,
                 VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,
                 VK_SHADER_STAGE_FRAGMENT_BIT,
                 "metallic_roughness_texture"},
                {descriptor_sets::material,
                 descriptor_bindings::occlusion_texture,
                 VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,
                 VK_SHADER_STAGE_FRAGMENT_BIT,
                 "occlusion_texture"},
                {descriptor_sets::material,
                 descriptor_bindings::emissive_texture,
                 VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,
                 VK_SHADER_STAGE_FRAGMENT_BIT,
                 "emissive_texture"},
            },
        .push_constants = {{VK_SHADER_STAGE_VERTEX_BIT,
                            64,
                            "ObjectPushConstants"}},
        .vertex_inputs =
            {
                {0, VK_FORMAT_R32G32B32_SFLOAT, "inPosition"},
                {1, VK_FORMAT_R32G32B32_SFLOAT, "inColor"},
                {2, VK_FORMAT_R32G32B32_SFLOAT, "inNormal"},
                {3, VK_FORMAT_R32G32_SFLOAT, "inUv"},
                {4, VK_FORMAT_R32G32B32A32_SFLOAT, "inTangent"},
            },
    };
}

ShaderInterfaceSpec make_basic_mesh_shader_spec()
{
    using namespace lg::render;
    return ShaderInterfaceSpec{
        .name = "basic mesh",
        .descriptors =
            {
                {descriptor_sets::global,
                 descriptor_bindings::camera,
                 VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER,
                 VK_SHADER_STAGE_VERTEX_BIT,
                 "camera"},
                {descriptor_sets::material,
                 descriptor_bindings::material_data,
                 VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER,
                 VK_SHADER_STAGE_FRAGMENT_BIT,
                 "material_data"},
            },
        .push_constants = {{VK_SHADER_STAGE_VERTEX_BIT,
                            64,
                            "ObjectPushConstants"}},
        .vertex_inputs =
            {
                {0, VK_FORMAT_R32G32B32_SFLOAT, "inPosition"},
                {1, VK_FORMAT_R32G32B32_SFLOAT, "inColor"},
            },
    };
}

ShaderInterfaceSpec make_shadow_shader_spec()
{
    return ShaderInterfaceSpec{
        .name = "shadow depth",
        .descriptors = {},
        .push_constants = {{VK_SHADER_STAGE_VERTEX_BIT,
                            128,
                            "ShadowPushConstants"}},
        .vertex_inputs = {{0, VK_FORMAT_R32G32B32_SFLOAT, "inPosition"}},
    };
}

ShaderInterfaceSpec make_skybox_shader_spec()
{
    using namespace lg::render;
    return ShaderInterfaceSpec{
        .name = "skybox",
        .descriptors =
            {
                {descriptor_sets::global,
                 descriptor_bindings::camera,
                 VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER,
                 VK_SHADER_STAGE_FRAGMENT_BIT,
                 "camera"},
                {descriptor_sets::material,
                 post_descriptor_bindings::source_color,
                 VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,
                 VK_SHADER_STAGE_FRAGMENT_BIT,
                 "environment"},
            },
    };
}

ShaderInterfaceSpec make_tone_map_shader_spec()
{
    using namespace lg::render;
    return ShaderInterfaceSpec{
        .name = "tone map",
        .descriptors =
            {
                {descriptor_sets::global,
                 post_descriptor_bindings::scene_color,
                 VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,
                 VK_SHADER_STAGE_FRAGMENT_BIT,
                 "scene_color"},
                {descriptor_sets::global,
                 post_descriptor_bindings::bloom_color,
                 VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,
                 VK_SHADER_STAGE_FRAGMENT_BIT,
                 "bloom_color"},
            },
        .push_constants = {{VK_SHADER_STAGE_FRAGMENT_BIT,
                            16,
                            "ToneMapPushConstants"}},
    };
}

ShaderInterfaceSpec make_bloom_extract_shader_spec()
{
    using namespace lg::render;
    return ShaderInterfaceSpec{
        .name = "bloom extract",
        .descriptors =
            {
                {descriptor_sets::global,
                 post_descriptor_bindings::source_color,
                 VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,
                 VK_SHADER_STAGE_FRAGMENT_BIT,
                 "source_color"},
            },
        .push_constants = {{VK_SHADER_STAGE_FRAGMENT_BIT,
                            16,
                            "BloomPushConstants"}},
    };
}

ShaderInterfaceSpec make_bloom_blur_shader_spec()
{
    using namespace lg::render;
    return ShaderInterfaceSpec{
        .name = "bloom blur",
        .descriptors =
            {
                {descriptor_sets::global,
                 post_descriptor_bindings::source_color,
                 VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,
                 VK_SHADER_STAGE_FRAGMENT_BIT,
                 "source_color"},
            },
        .push_constants = {{VK_SHADER_STAGE_FRAGMENT_BIT,
                            16,
                            "BlurPushConstants"}},
    };
}

ShaderInterfaceSpec make_triangle_shader_spec()
{
    return ShaderInterfaceSpec{.name = "triangle"};
}

ShaderInterfaceSpec make_compute_image_shader_spec()
{
    return ShaderInterfaceSpec{
        .name = "compute image",
        .descriptors = {{0,
                         0,
                         VK_DESCRIPTOR_TYPE_STORAGE_IMAGE,
                         VK_SHADER_STAGE_COMPUTE_BIT,
                         "outImage"}},
        .push_constants = {{VK_SHADER_STAGE_COMPUTE_BIT,
                            16,
                            "ComputeImagePushConstants"}},
    };
}

ShaderInterfaceSpec make_buffer_update_shader_spec()
{
    return ShaderInterfaceSpec{
        .name = "buffer update",
        .descriptors = {{0,
                         0,
                         VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,
                         VK_SHADER_STAGE_COMPUTE_BIT,
                         "BufferUpdateData"}},
        .push_constants = {{VK_SHADER_STAGE_COMPUTE_BIT,
                            16,
                            "BufferUpdatePushConstants"}},
    };
}

ShaderInterfaceSpec make_particle_update_shader_spec()
{
    return ShaderInterfaceSpec{
        .name = "particle update",
        .descriptors = {{0,
                         0,
                         VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,
                         VK_SHADER_STAGE_COMPUTE_BIT,
                         "ParticleBuffer"}},
        .push_constants = {{VK_SHADER_STAGE_COMPUTE_BIT,
                            32,
                            "ParticleUpdatePushConstants"}},
    };
}

ShaderInterfaceSpec make_particle_billboard_shader_spec()
{
    return ShaderInterfaceSpec{
        .name = "particle billboard",
        .descriptors = {{0,
                         0,
                         VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,
                         VK_SHADER_STAGE_VERTEX_BIT,
                         "ParticleBuffer"}},
        .push_constants = {{VK_SHADER_STAGE_VERTEX_BIT,
                            16,
                            "ParticleRenderPushConstants"}},
    };
}

ShaderInterfaceSpec make_spatial_hash_reset_shader_spec()
{
    return ShaderInterfaceSpec{
        .name = "spatial hash reset",
        .descriptors = {{0,
                         0,
                         VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,
                         VK_SHADER_STAGE_COMPUTE_BIT,
                         "SpatialHashCells"}},
        .push_constants = {{VK_SHADER_STAGE_COMPUTE_BIT,
                            16,
                            "SpatialHashResetPushConstants"}},
    };
}

ShaderInterfaceSpec make_spatial_hash_build_shader_spec()
{
    return ShaderInterfaceSpec{
        .name = "spatial hash build",
        .descriptors = {{0,
                         0,
                         VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,
                         VK_SHADER_STAGE_COMPUTE_BIT,
                         "ParticleBuffer"},
                        {0,
                         1,
                         VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,
                         VK_SHADER_STAGE_COMPUTE_BIT,
                         "SpatialHashCells"},
                        {0,
                         2,
                         VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,
                         VK_SHADER_STAGE_COMPUTE_BIT,
                         "SpatialHashCellIndices"}},
        .push_constants = {{VK_SHADER_STAGE_COMPUTE_BIT,
                            48,
                            "SpatialHashBuildPushConstants"}},
    };
}

ShaderInterfaceSpec make_particle_collision_shader_spec()
{
    return ShaderInterfaceSpec{
        .name = "particle collision",
        .descriptors = {{0,
                         0,
                         VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,
                         VK_SHADER_STAGE_COMPUTE_BIT,
                         "ParticleBuffer"},
                        {0,
                         1,
                         VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,
                         VK_SHADER_STAGE_COMPUTE_BIT,
                         "SpatialHashCells"},
                        {0,
                         2,
                         VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,
                         VK_SHADER_STAGE_COMPUTE_BIT,
                         "SpatialHashCellIndices"}},
        .push_constants = {{VK_SHADER_STAGE_COMPUTE_BIT,
                            64,
                            "ParticleCollisionPushConstants"}},
    };
}

ShaderInterfaceSpec make_boids_update_shader_spec()
{
    return ShaderInterfaceSpec{
        .name = "boids update",
        .descriptors = {{0,
                         0,
                         VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,
                         VK_SHADER_STAGE_COMPUTE_BIT,
                         "BoidBuffer"},
                        {0,
                         1,
                         VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,
                         VK_SHADER_STAGE_COMPUTE_BIT,
                         "SpatialHashCells"},
                        {0,
                         2,
                         VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,
                         VK_SHADER_STAGE_COMPUTE_BIT,
                         "SpatialHashCellIndices"}},
        .push_constants = {{VK_SHADER_STAGE_COMPUTE_BIT,
                            96,
                            "BoidUpdatePushConstants"}},
    };
}

ShaderInterfaceSpec make_boid_billboard_shader_spec()
{
    return ShaderInterfaceSpec{
        .name = "boid billboard",
        .descriptors = {{0,
                         0,
                         VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,
                         VK_SHADER_STAGE_VERTEX_BIT,
                         "BoidBuffer"}},
        .push_constants = {{VK_SHADER_STAGE_VERTEX_BIT,
                            16,
                            "BoidRenderPushConstants"}},
    };
}

ShaderInterfaceSpec make_cloth_integrate_shader_spec()
{
    return ShaderInterfaceSpec{
        .name = "cloth integrate",
        .descriptors = {{0,
                         0,
                         VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,
                         VK_SHADER_STAGE_COMPUTE_BIT,
                         "ClothParticles"}},
        .push_constants = {{VK_SHADER_STAGE_COMPUTE_BIT,
                            32,
                            "ClothIntegratePushConstants"}},
    };
}

ShaderInterfaceSpec make_cloth_constraints_shader_spec()
{
    return ShaderInterfaceSpec{
        .name = "cloth constraints",
        .descriptors = {{0,
                         0,
                         VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,
                         VK_SHADER_STAGE_COMPUTE_BIT,
                         "ClothParticles"},
                        {0,
                         1,
                         VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,
                         VK_SHADER_STAGE_COMPUTE_BIT,
                         "ClothConstraints"}},
        .push_constants = {{VK_SHADER_STAGE_COMPUTE_BIT,
                            16,
                            "ClothConstraintPushConstants"}},
    };
}

ShaderInterfaceSpec make_cloth_points_shader_spec()
{
    return ShaderInterfaceSpec{
        .name = "cloth points",
        .descriptors = {{0,
                         0,
                         VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,
                         VK_SHADER_STAGE_VERTEX_BIT,
                         "ClothParticles"}},
        .push_constants = {{VK_SHADER_STAGE_VERTEX_BIT,
                            16,
                            "ClothRenderPushConstants"}},
    };
}

ShaderInterfaceSpec make_sdf_preview_shader_spec()
{
    return ShaderInterfaceSpec{
        .name = "sdf preview",
        .descriptors = {{0,
                         0,
                         VK_DESCRIPTOR_TYPE_STORAGE_IMAGE,
                         VK_SHADER_STAGE_COMPUTE_BIT,
                         "outImage"}},
        .push_constants = {{VK_SHADER_STAGE_COMPUTE_BIT,
                            32,
                            "SdfPreviewPushConstants"}},
    };
}

ShaderInterfaceSpec make_terrain_heightmap_shader_spec()
{
    return ShaderInterfaceSpec{
        .name = "terrain heightmap",
        .descriptors = {{0,
                         0,
                         VK_DESCRIPTOR_TYPE_STORAGE_IMAGE,
                         VK_SHADER_STAGE_COMPUTE_BIT,
                         "heightImage"},
                        {0,
                         1,
                         VK_DESCRIPTOR_TYPE_STORAGE_IMAGE,
                         VK_SHADER_STAGE_COMPUTE_BIT,
                         "normalImage"}},
        .push_constants = {{VK_SHADER_STAGE_COMPUTE_BIT,
                            32,
                            "TerrainHeightmapPushConstants"}},
    };
}

ShaderInterfaceSpec make_terrain_grid_shader_spec()
{
    return ShaderInterfaceSpec{
        .name = "terrain grid",
        .descriptors = {{0,
                         0,
                         VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,
                         VK_SHADER_STAGE_VERTEX_BIT,
                         "heightMap"},
                        {0,
                         1,
                         VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,
                         VK_SHADER_STAGE_FRAGMENT_BIT,
                         "normalMap"}},
        .push_constants = {{VK_SHADER_STAGE_VERTEX_BIT,
                            32,
                            "TerrainRenderPushConstants"}},
    };
}

ShaderInterfaceSpec make_field_update_shader_spec()
{
    return ShaderInterfaceSpec{
        .name = "field update",
        .descriptors = {{0,
                         0,
                         VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,
                         VK_SHADER_STAGE_COMPUTE_BIT,
                         "FieldRead"},
                        {0,
                         1,
                         VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,
                         VK_SHADER_STAGE_COMPUTE_BIT,
                         "FieldWrite"},
                        {0,
                         2,
                         VK_DESCRIPTOR_TYPE_STORAGE_IMAGE,
                         VK_SHADER_STAGE_COMPUTE_BIT,
                         "outImage"}},
        .push_constants = {{VK_SHADER_STAGE_COMPUTE_BIT,
                            32,
                            "FieldUpdatePushConstants"}},
    };
}

ShaderInterfaceSpec make_field_brush_shader_spec()
{
    return ShaderInterfaceSpec{
        .name = "field brush",
        .descriptors = {{0,
                         0,
                         VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,
                         VK_SHADER_STAGE_COMPUTE_BIT,
                         "FieldWrite"}},
        .push_constants = {{VK_SHADER_STAGE_COMPUTE_BIT,
                            32,
                            "FieldBrushPushConstants"}},
    };
}

ShaderInterfaceSpec make_path_trace_shader_spec()
{
    return ShaderInterfaceSpec{
        .name = "compute path trace",
        .descriptors = {{0,
                         0,
                         VK_DESCRIPTOR_TYPE_STORAGE_IMAGE,
                         VK_SHADER_STAGE_COMPUTE_BIT,
                         "rawRadiance"}},
        .push_constants = {{VK_SHADER_STAGE_COMPUTE_BIT,
                            32,
                            "PathTraceParams"}},
    };
}

ShaderInterfaceSpec make_atrous_denoise_shader_spec()
{
    return ShaderInterfaceSpec{
        .name = "a-trous denoise",
        .descriptors = {{0,
                         0,
                         VK_DESCRIPTOR_TYPE_STORAGE_IMAGE,
                         VK_SHADER_STAGE_COMPUTE_BIT,
                         "rawRadiance"},
                        {0,
                         1,
                         VK_DESCRIPTOR_TYPE_STORAGE_IMAGE,
                         VK_SHADER_STAGE_COMPUTE_BIT,
                         "denoisedRadiance"}},
        .push_constants = {{VK_SHADER_STAGE_COMPUTE_BIT, 4, "DenoiseParams"}},
    };
}

ShaderInterfaceSpec make_spacetime_black_hole_shader_spec()
{
    return ShaderInterfaceSpec{
        .name = "spacetime visualizations",
        .descriptors = {{0,
                         0,
                         VK_DESCRIPTOR_TYPE_STORAGE_IMAGE,
                         VK_SHADER_STAGE_COMPUTE_BIT,
                         "outImage"},
                        {0,
                         1,
                         VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,
                         VK_SHADER_STAGE_COMPUTE_BIT,
                         "sourceSceneColor"},
                        {0,
                         2,
                         VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,
                         VK_SHADER_STAGE_COMPUTE_BIT,
                         "geodesicLut"},
                        {0,
                         3,
                         VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,
                         VK_SHADER_STAGE_COMPUTE_BIT,
                         "geodesicDiagnosticsLut"},
                        {0,
                         4,
                         VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,
                         VK_SHADER_STAGE_COMPUTE_BIT,
                         "starGalaxyMap"},
                        {0,
                         5,
                         VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER,
                         VK_SHADER_STAGE_COMPUTE_BIT,
                         "frameData"},
                        {0,
                         6,
                         VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,
                         VK_SHADER_STAGE_COMPUTE_BIT,
                         "diskNoiseAtlas"}},
        .push_constants = {{VK_SHADER_STAGE_COMPUTE_BIT,
                            16,
                            "SpacetimePushConstants"}},
    };
}
} // namespace lg::vk
