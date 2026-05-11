void BloomPass::create_sampler()
{
    const VkSamplerCreateInfo create_info{
        .sType = VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO,
        .pNext = nullptr,
        .flags = 0,
        .magFilter = VK_FILTER_LINEAR,
        .minFilter = VK_FILTER_LINEAR,
        .mipmapMode = VK_SAMPLER_MIPMAP_MODE_NEAREST,
        .addressModeU = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE,
        .addressModeV = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE,
        .addressModeW = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE,
        .mipLodBias = 0.0F,
        .anisotropyEnable = VK_FALSE,
        .maxAnisotropy = 1.0F,
        .compareEnable = VK_FALSE,
        .compareOp = VK_COMPARE_OP_ALWAYS,
        .minLod = 0.0F,
        .maxLod = 1.0F,
        .borderColor = VK_BORDER_COLOR_INT_OPAQUE_BLACK,
        .unnormalizedCoordinates = VK_FALSE,
    };

    check_vk(vkCreateSampler(device_, &create_info, nullptr, &sampler_),
             "Failed to create bloom sampler.");
    vk::set_object_name(device_,
                        VK_OBJECT_TYPE_SAMPLER,
                        vk::object_handle(sampler_),
                        "Bloom Sampler");
}

void BloomPass::destroy_sampler() noexcept
{
    if (sampler_ != VK_NULL_HANDLE) {
        vkDestroySampler(device_, sampler_, nullptr);
        sampler_ = VK_NULL_HANDLE;
    }
}

void BloomPass::create_layout()
{
    const VkDescriptorSetLayoutBinding source_binding{
        .binding = render::post_descriptor_bindings::source_color,
        .descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,
        .descriptorCount = 1,
        .stageFlags = VK_SHADER_STAGE_FRAGMENT_BIT,
        .pImmutableSamplers = nullptr,
    };
    const std::array bindings{source_binding};
    descriptor_layout_ = vk::DescriptorSetLayout{
        device_, bindings, "Bloom Source Descriptor Set Layout"};
}

void BloomPass::create_pipelines(VkFormat color_format)
{
    const std::array descriptor_layouts{descriptor_layout_.handle()};
    const VkPushConstantRange push_constants{
        .stageFlags = VK_SHADER_STAGE_FRAGMENT_BIT,
        .offset = 0,
        .size = sizeof(BloomPushConstants),
    };
    const vk::GraphicsPipelineCreateInfo base_info{
        .color_format = color_format,
        .depth_format = VK_FORMAT_UNDEFINED,
        .vertex_shader = vertex_shader_.handle(),
        .fragment_shader = extract_shader_.handle(),
        .vertex_bindings = {},
        .vertex_attributes = {},
        .descriptor_set_layouts = descriptor_layouts,
        .push_constant_ranges = std::span{&push_constants, 1},
        .debug_name = "Bloom Extract",
        .depth_test_enabled = false,
    };
    extract_pipeline_ = vk::GraphicsPipeline{device_, base_info};

    auto blur_info = base_info;
    blur_info.fragment_shader = blur_shader_.handle();
    blur_info.debug_name = "Bloom Blur";
    blur_pipeline_ = vk::GraphicsPipeline{device_, blur_info};
}

void BloomPass::create_resources(VkExtent2D source_extent,
                                 VkFormat color_format)
{
    if (allocator_ == nullptr) {
        throw std::runtime_error("Bloom pass has no allocator.");
    }

    extent_ = render::bloom_downsample_extent(source_extent);
    const auto create_image = [this, color_format](std::string_view name) {
        return vk::Image{
            *allocator_,
            vk::ImageCreateInfo{
                .extent = extent_,
                .format = color_format,
                .usage = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT |
                         VK_IMAGE_USAGE_SAMPLED_BIT,
                .aspect = VK_IMAGE_ASPECT_COLOR_BIT,
                .memory_usage = VMA_MEMORY_USAGE_AUTO_PREFER_DEVICE,
                .debug_name = name,
            },
        };
    };

    extract_image_ = create_image("Bloom Extract");
    blur_image_ = create_image("Bloom Blur Ping");
    update_internal_descriptors();
}

void BloomPass::update_internal_descriptors()
{
    vk::write_combined_image_sampler_descriptor(
        device_,
        blur_x_descriptor_set_,
        render::post_descriptor_bindings::source_color,
        sampler_,
        extract_image_.view(),
        descriptor_layout());
    vk::write_combined_image_sampler_descriptor(
        device_,
        blur_y_descriptor_set_,
        render::post_descriptor_bindings::source_color,
        sampler_,
        blur_image_.view(),
        descriptor_layout());
}

