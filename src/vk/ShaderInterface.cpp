#include "vk/ShaderInterface.hpp"

#include "render/DescriptorModel.hpp"
#include "vk/ShaderModule.hpp"

#include <spirv-reflect/spirv_reflect.h>

#include <algorithm>
#include <cstddef>
#include <memory>
#include <stdexcept>
#include <string_view>

namespace lg::vk {
namespace {

[[nodiscard]] std::string reflected_name(const char* name)
{
    return name == nullptr ? std::string{} : std::string{name};
}

[[nodiscard]] std::string
descriptor_key(const ShaderDescriptorBindingSpec& descriptor)
{
    return std::to_string(descriptor.set) + ":" +
           std::to_string(descriptor.binding);
}

[[nodiscard]] bool same_binding(const ShaderDescriptorBindingSpec& left,
                                const ShaderDescriptorBindingSpec& right)
{
    return left.set == right.set && left.binding == right.binding;
}

void reflect_vertex_input(const SpvReflectInterfaceVariable& input,
                          std::vector<ShaderVertexInputSpec>& inputs)
{
    if (input.member_count != 0) {
        for (const auto& member :
             std::span{input.members, input.member_count}) {
            reflect_vertex_input(member, inputs);
        }
    } else if ((input.decoration_flags & SPV_REFLECT_DECORATION_BUILT_IN) ==
               0) {
        if (input.format == SPV_REFLECT_FORMAT_UNDEFINED ||
            input.location == UINT32_MAX) {
            throw std::runtime_error("Cannot reflect SPIR-V vertex input '" +
                                     reflected_name(input.name) + "'.");
        }
        inputs.push_back(ShaderVertexInputSpec{
            .location = input.location,
            .format = static_cast<VkFormat>(input.format),
            .name = reflected_name(input.name),
        });
    }
}

void validate_descriptors(const ShaderInterfaceSpec& spec,
                          std::span<const ReflectedShaderInterface> interfaces,
                          std::vector<std::string>& diagnostics)
{
    std::vector<ShaderDescriptorBindingSpec> descriptors{};
    for (const auto& reflected : interfaces) {
        for (const auto& descriptor : reflected.descriptors) {
            const auto existing = std::ranges::find_if(
                descriptors, [&descriptor](const auto& binding) {
                    return same_binding(binding, descriptor);
                });
            if (existing == descriptors.end()) {
                descriptors.push_back(descriptor);
                continue;
            }
            if (existing->descriptor_type != descriptor.descriptor_type ||
                existing->descriptor_count != descriptor.descriptor_count) {
                diagnostics.push_back(
                    spec.name +
                    " has incompatible descriptor declarations "
                    "at set " +
                    descriptor_key(descriptor) + ".");
            }
            existing->stages |= descriptor.stages;
        }
    }

    for (const auto& expected : spec.descriptors) {
        const auto observed =
            std::ranges::find_if(descriptors, [&expected](const auto& binding) {
                return same_binding(binding, expected);
            });
        const auto label = "descriptor '" + expected.name + "' at set " +
                           descriptor_key(expected);
        if (observed == descriptors.end()) {
            diagnostics.push_back(spec.name + " missing " + label + ".");
            continue;
        }
        if (observed->descriptor_type != expected.descriptor_type) {
            diagnostics.push_back(spec.name + " " + label +
                                  " has wrong descriptor type.");
        }
        if (observed->descriptor_count != expected.descriptor_count) {
            diagnostics.push_back(
                spec.name + " " + label +
                " has wrong descriptor count (expected " +
                std::to_string(expected.descriptor_count) + ", reflected " +
                std::to_string(observed->descriptor_count) + ").");
        }
        if (observed->stages != expected.stages) {
            diagnostics.push_back(spec.name + " " + label +
                                  " has wrong shader stage visibility.");
        }
    }

    for (const auto& observed : descriptors) {
        if (!std::ranges::any_of(spec.descriptors,
                                 [&observed](const auto& expected) {
                                     return same_binding(observed, expected);
                                 })) {
            diagnostics.push_back(spec.name + " has unexpected descriptor '" +
                                  observed.name + "' at set " +
                                  descriptor_key(observed) + ".");
        }
    }
}

[[nodiscard]] std::uint64_t range_end(const ShaderPushConstantSpec& range)
{
    return static_cast<std::uint64_t>(range.offset) + range.size;
}

void validate_push_constants(
    const ShaderInterfaceSpec& spec,
    std::span<const ReflectedShaderInterface> interfaces,
    std::vector<std::string>& diagnostics)
{
    VkShaderStageFlags expected_stages{0};
    for (const auto& expected : spec.push_constants) {
        expected_stages |= expected.stages;
        VkShaderStageFlags observed_stages{0};
        for (const auto& reflected : interfaces) {
            for (const auto& observed : reflected.push_constants) {
                const auto stages = expected.stages & observed.stages;
                if (stages == 0) {
                    continue;
                }
                observed_stages |= stages;
                if (expected.offset > observed.offset ||
                    range_end(expected) < range_end(observed)) {
                    diagnostics.push_back(
                        spec.name + " push constant '" + expected.name +
                        "' has a range that does not cover the reflected bytes "
                        "[" +
                        std::to_string(observed.offset) + ", " +
                        std::to_string(range_end(observed)) + ").");
                }
            }
        }
        if (observed_stages != expected.stages) {
            diagnostics.push_back(spec.name + " missing push constant '" +
                                  expected.name +
                                  "' for the expected shader stages.");
        }
    }

    for (const auto& reflected : interfaces) {
        for (const auto& observed : reflected.push_constants) {
            if ((observed.stages & ~expected_stages) != 0) {
                diagnostics.push_back(spec.name +
                                      " has unexpected push constant '" +
                                      observed.name + "' in a shader stage.");
            }
        }
    }
}

void validate_vertex_inputs(
    const ShaderInterfaceSpec& spec,
    std::span<const ReflectedShaderInterface> interfaces,
    std::vector<std::string>& diagnostics)
{
    std::vector<ShaderVertexInputSpec> inputs{};
    for (const auto& reflected : interfaces) {
        inputs.insert(inputs.end(),
                      reflected.vertex_inputs.begin(),
                      reflected.vertex_inputs.end());
    }

    for (const auto& expected : spec.vertex_inputs) {
        const auto observed = std::ranges::find(
            inputs, expected.location, &ShaderVertexInputSpec::location);
        const auto label = "vertex input location " +
                           std::to_string(expected.location) + " ('" +
                           expected.name + "')";
        if (observed == inputs.end()) {
            diagnostics.push_back(spec.name + " missing " + label + ".");
        } else if (observed->format != expected.format) {
            diagnostics.push_back(spec.name + " " + label +
                                  " has wrong vertex input format.");
        }
    }

    for (const auto& observed : inputs) {
        if (std::ranges::find(spec.vertex_inputs,
                              observed.location,
                              &ShaderVertexInputSpec::location) ==
            spec.vertex_inputs.end()) {
            diagnostics.push_back(spec.name +
                                  " has unexpected vertex input location " +
                                  std::to_string(observed.location) + ".");
        }
    }
}

} // namespace

ReflectedShaderInterface
reflect_shader_interface(std::span<const std::uint32_t> words)
{
    constexpr std::size_t spirv_header_words = 5;
    if (words.size() < spirv_header_words) {
        throw std::runtime_error("SPIR-V module is missing a complete header.");
    }

    SpvReflectShaderModule module{};
    const auto status =
        spvReflectCreateShaderModule2(SPV_REFLECT_MODULE_FLAG_NO_COPY,
                                      words.size_bytes(),
                                      words.data(),
                                      &module);
    if (status != SPV_REFLECT_RESULT_SUCCESS) {
        throw std::runtime_error(
            "SPIRV-Reflect could not read the module (result " +
            std::to_string(status) + ").");
    }
    const std::unique_ptr<SpvReflectShaderModule,
                          decltype(&spvReflectDestroyShaderModule)>
        cleanup{&module, spvReflectDestroyShaderModule};

    if (module.entry_point_count != 1 || module.entry_point_name == nullptr ||
        std::string_view{module.entry_point_name} != "main") {
        throw std::runtime_error(
            "Shader module must have one SPIR-V entry point named 'main'.");
    }

    ReflectedShaderInterface reflected{
        .stage = static_cast<VkShaderStageFlags>(module.shader_stage),
    };
    reflected.descriptors.reserve(module.descriptor_binding_count);
    for (const auto& binding : std::span{module.descriptor_bindings,
                                         module.descriptor_binding_count}) {
        reflected.descriptors.push_back(ShaderDescriptorBindingSpec{
            .set = binding.set,
            .binding = binding.binding,
            .descriptor_type =
                static_cast<VkDescriptorType>(binding.descriptor_type),
            .stages = reflected.stage,
            .name = reflected_name(binding.name),
            .descriptor_count = binding.count,
        });
    }

    reflected.push_constants.reserve(module.push_constant_block_count);
    for (const auto& block : std::span{module.push_constant_blocks,
                                       module.push_constant_block_count}) {
        if (block.size <= block.offset) {
            throw std::runtime_error(
                "Invalid SPIR-V push constant byte range.");
        }
        // SPIRV-Reflect measures this block's size from byte zero.
        reflected.push_constants.push_back(ShaderPushConstantSpec{
            .stages = reflected.stage,
            .size = block.size - block.offset,
            .name = reflected_name(block.name),
            .offset = block.offset,
        });
    }

    if (reflected.stage == VK_SHADER_STAGE_VERTEX_BIT) {
        for (const auto* input :
             std::span{module.input_variables, module.input_variable_count}) {
            reflect_vertex_input(*input, reflected.vertex_inputs);
        }
    }

    return reflected;
}

std::vector<std::string>
validate_shader_interface(const ShaderInterfaceSpec& spec,
                          std::span<const ReflectedShaderInterface> interfaces)
{
    if (interfaces.empty()) {
        return {spec.name + " has no shader modules to validate."};
    }

    std::vector<std::string> diagnostics{};
    validate_descriptors(spec, interfaces, diagnostics);
    validate_push_constants(spec, interfaces, diagnostics);
    validate_vertex_inputs(spec, interfaces, diagnostics);
    return diagnostics;
}

void require_shader_interface(
    const ShaderInterfaceSpec& spec,
    std::span<const ReflectedShaderInterface> interfaces)
{
    const auto diagnostics = validate_shader_interface(spec, interfaces);
    if (!diagnostics.empty()) {
        throw std::runtime_error("Shader interface validation failed: " +
                                 diagnostics.front());
    }
}

std::vector<std::string>
validate_shader_modules(const ShaderInterfaceSpec& spec,
                        std::span<const std::filesystem::path> modules)
{
    std::vector<ReflectedShaderInterface> interfaces{};
    interfaces.reserve(modules.size());
    std::vector<std::string> diagnostics{};
    for (const auto& path : modules) {
        try {
            interfaces.push_back(
                reflect_shader_interface(read_spirv_words(path)));
        } catch (const std::runtime_error& error) {
            diagnostics.push_back(spec.name + " could not reflect '" +
                                  path.string() + "': " + error.what());
        }
    }
    return diagnostics.empty() ? validate_shader_interface(spec, interfaces)
                               : diagnostics;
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
