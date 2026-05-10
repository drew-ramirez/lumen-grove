#include "render/ImGuiLayer.hpp"

#include <imgui.h>
#include <imgui_impl_glfw.h>
#include <imgui_impl_vulkan.h>

#include <GLFW/glfw3.h>

#include <stdexcept>

namespace lg::render {
namespace {

constexpr float kDebugUiScale = 2.0F;

void check_vk(VkResult result, const char* message)
{
    if (result != VK_SUCCESS) {
        throw std::runtime_error(message);
    }
}

void imgui_check_vk(VkResult result)
{
    check_vk(result, "Dear ImGui Vulkan backend call failed.");
}

[[nodiscard]] ImGui_ImplVulkan_PipelineInfo
imgui_pipeline_info(VkRenderPass render_pass)
{
    ImGui_ImplVulkan_PipelineInfo pipeline_info{};
    pipeline_info.RenderPass = render_pass;
    pipeline_info.Subpass = 0;
    pipeline_info.MSAASamples = VK_SAMPLE_COUNT_1_BIT;
    return pipeline_info;
}

} // namespace

ImGuiLayer::ImGuiLayer(const ImGuiLayerCreateInfo& create_info)
    : device_{create_info.device}
{
    if (create_info.window == nullptr ||
        create_info.instance == VK_NULL_HANDLE ||
        create_info.physical_device == VK_NULL_HANDLE ||
        create_info.device == VK_NULL_HANDLE ||
        create_info.queue == VK_NULL_HANDLE ||
        create_info.color_format == VK_FORMAT_UNDEFINED) {
        throw std::runtime_error(
            "Cannot initialize Dear ImGui with null handles.");
    }

    bool imgui_context_created = false;
    try {
        create_render_pass(create_info.color_format);
        create_framebuffers(create_info.extent, create_info.image_views);

        IMGUI_CHECKVERSION();
        ImGui::CreateContext();
        imgui_context_created = true;
        auto& io = ImGui::GetIO();
        io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;
        io.FontGlobalScale = kDebugUiScale;
        ImGui::StyleColorsDark();
        ImGui::GetStyle().ScaleAllSizes(kDebugUiScale);

        if (!ImGui_ImplGlfw_InitForVulkan(create_info.window, true)) {
            throw std::runtime_error(
                "Failed to initialize Dear ImGui GLFW backend.");
        }

        ImGui_ImplVulkan_InitInfo init_info{};
        init_info.ApiVersion = VK_API_VERSION_1_3;
        init_info.Instance = create_info.instance;
        init_info.PhysicalDevice = create_info.physical_device;
        init_info.Device = create_info.device;
        init_info.QueueFamily = create_info.queue_family;
        init_info.Queue = create_info.queue;
        init_info.DescriptorPoolSize = 64;
        init_info.MinImageCount = create_info.min_image_count;
        init_info.ImageCount = create_info.image_count;
        init_info.CheckVkResultFn = imgui_check_vk;
        init_info.UseDynamicRendering = false;
        init_info.PipelineInfoMain = imgui_pipeline_info(render_pass_);

        if (!ImGui_ImplVulkan_Init(&init_info)) {
            throw std::runtime_error(
                "Failed to initialize Dear ImGui Vulkan backend.");
        }
        initialized_ = true;
    } catch (...) {
        if (imgui_context_created) {
            auto& io = ImGui::GetIO();
            if (io.BackendRendererUserData != nullptr) {
                ImGui_ImplVulkan_Shutdown();
            }
            if (io.BackendPlatformUserData != nullptr) {
                ImGui_ImplGlfw_Shutdown();
            }
            ImGui::DestroyContext();
        }
        destroy_framebuffers();
        destroy_render_pass();
        throw;
    }
}

ImGuiLayer::~ImGuiLayer()
{
    destroy();
}

void ImGuiLayer::begin_frame()
{
    if (!initialized_) {
        return;
    }
    ImGui_ImplVulkan_NewFrame();
    ImGui_ImplGlfw_NewFrame();
    ImGui::NewFrame();
}

void ImGuiLayer::build_debug_panel(const RendererStats& stats)
{
    if (!initialized_ || !show_stats_) {
        return;
    }

    ImGui::Begin("Renderer", &show_stats_, ImGuiWindowFlags_AlwaysAutoResize);
    ImGui::Text("Frame %.2f ms (%.1f FPS)", stats.frame_time_ms, stats.fps);
    ImGui::Text("Swapchain %ux%u, %zu images",
                stats.swapchain_extent.width,
                stats.swapchain_extent.height,
                stats.swapchain_image_count);
    ImGui::Text("Format %d", static_cast<int>(stats.swapchain_format));
    ImGui::Text(
        "Draws %u, instances %u", stats.draw_count, stats.instance_count);
    ImGui::Text("Texture mips %u", stats.texture_mip_levels);
    ImGui::Text("GPU estimate %.2f MiB",
                static_cast<double>(stats.estimated_gpu_bytes) /
                    (1024.0 * 1024.0));
    ImGui::Separator();
    ImGui::Checkbox("Debug clear color", &use_debug_clear_color_);
    ImGui::BeginDisabled(!use_debug_clear_color_);
    ImGui::ColorEdit3("Clear color", debug_clear_color_.data());
    ImGui::EndDisabled();
    ImGui::End();
}

void ImGuiLayer::render(VkCommandBuffer command_buffer,
                        std::uint32_t image_index)
{
    if (!initialized_) {
        return;
    }
    ImGui::Render();
    const VkRenderPassBeginInfo begin_info{
        .sType = VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO,
        .pNext = nullptr,
        .renderPass = render_pass_,
        .framebuffer = framebuffers_.at(image_index),
        .renderArea =
            VkRect2D{
                .offset = VkOffset2D{.x = 0, .y = 0},
                .extent = extent_,
            },
        .clearValueCount = 0,
        .pClearValues = nullptr,
    };
    vkCmdBeginRenderPass(
        command_buffer, &begin_info, VK_SUBPASS_CONTENTS_INLINE);
    ImGui_ImplVulkan_RenderDrawData(ImGui::GetDrawData(), command_buffer);
    vkCmdEndRenderPass(command_buffer);
}

bool ImGuiLayer::wants_keyboard() const noexcept
{
    return initialized_ && ImGui::GetIO().WantCaptureKeyboard;
}

bool ImGuiLayer::wants_mouse() const noexcept
{
    return initialized_ && ImGui::GetIO().WantCaptureMouse;
}

void ImGuiLayer::destroy() noexcept
{
    if (initialized_) {
        ImGui_ImplVulkan_Shutdown();
        ImGui_ImplGlfw_Shutdown();
        ImGui::DestroyContext();
        initialized_ = false;
    }
    destroy_framebuffers();
    destroy_render_pass();
}

void ImGuiLayer::destroy_framebuffers() noexcept
{
    for (const auto framebuffer : framebuffers_) {
        vkDestroyFramebuffer(device_, framebuffer, nullptr);
    }
    framebuffers_.clear();
}

void ImGuiLayer::destroy_render_pass() noexcept
{
    if (render_pass_ != VK_NULL_HANDLE) {
        vkDestroyRenderPass(device_, render_pass_, nullptr);
        render_pass_ = VK_NULL_HANDLE;
    }
}

void ImGuiLayer::create_render_pass(VkFormat color_format)
{
    const VkAttachmentDescription color_attachment{
        .flags = 0,
        .format = color_format,
        .samples = VK_SAMPLE_COUNT_1_BIT,
        .loadOp = VK_ATTACHMENT_LOAD_OP_LOAD,
        .storeOp = VK_ATTACHMENT_STORE_OP_STORE,
        .stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE,
        .stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE,
        .initialLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,
        .finalLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,
    };
    const VkAttachmentReference color_reference{
        .attachment = 0,
        .layout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,
    };
    const VkSubpassDescription subpass{
        .flags = 0,
        .pipelineBindPoint = VK_PIPELINE_BIND_POINT_GRAPHICS,
        .inputAttachmentCount = 0,
        .pInputAttachments = nullptr,
        .colorAttachmentCount = 1,
        .pColorAttachments = &color_reference,
        .pResolveAttachments = nullptr,
        .pDepthStencilAttachment = nullptr,
        .preserveAttachmentCount = 0,
        .pPreserveAttachments = nullptr,
    };
    const VkSubpassDependency dependency{
        .srcSubpass = VK_SUBPASS_EXTERNAL,
        .dstSubpass = 0,
        .srcStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT,
        .dstStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT,
        .srcAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT,
        .dstAccessMask = VK_ACCESS_COLOR_ATTACHMENT_READ_BIT |
                         VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT,
        .dependencyFlags = VK_DEPENDENCY_BY_REGION_BIT,
    };
    const VkRenderPassCreateInfo create_info{
        .sType = VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO,
        .pNext = nullptr,
        .flags = 0,
        .attachmentCount = 1,
        .pAttachments = &color_attachment,
        .subpassCount = 1,
        .pSubpasses = &subpass,
        .dependencyCount = 1,
        .pDependencies = &dependency,
    };

    check_vk(vkCreateRenderPass(device_, &create_info, nullptr, &render_pass_),
             "Failed to create Dear ImGui render pass.");
}

void ImGuiLayer::create_framebuffers(VkExtent2D extent,
                                     std::span<const VkImageView> image_views)
{
    if (render_pass_ == VK_NULL_HANDLE || image_views.empty()) {
        throw std::runtime_error(
            "Cannot create Dear ImGui framebuffers without a render pass and "
            "swapchain image views.");
    }

    destroy_framebuffers();
    extent_ = extent;
    framebuffers_.resize(image_views.size(), VK_NULL_HANDLE);
    for (std::size_t index = 0; index < image_views.size(); ++index) {
        const VkImageView attachments[] = {image_views[index]};
        const VkFramebufferCreateInfo create_info{
            .sType = VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO,
            .pNext = nullptr,
            .flags = 0,
            .renderPass = render_pass_,
            .attachmentCount = 1,
            .pAttachments = attachments,
            .width = extent.width,
            .height = extent.height,
            .layers = 1,
        };
        check_vk(vkCreateFramebuffer(
                     device_, &create_info, nullptr, &framebuffers_[index]),
                 "Failed to create Dear ImGui framebuffer.");
    }
}

} // namespace lg::render
