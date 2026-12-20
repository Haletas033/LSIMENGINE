#ifndef LSIM_RENDERPASS_H
#define LSIM_RENDERPASS_H

#include <expected>
#include <span>
#include <vulkan/vulkan_core.h>

#include "LSIMtypes.h"
#include "swapchain.h"
class RenderPass {
private:
        VkDevice device = VK_NULL_HANDLE;
        VkRenderPass renderPass = VK_NULL_HANDLE;

public:
        struct AttachmentDescriptor {
                VkFormat format;
                VkAttachmentLoadOp loadOp;
                VkAttachmentStoreOp storeOp;
                VkImageLayout initialLayout;
                VkImageLayout finalLayout;
                bool isDepth;
        };

        RenderPass() = default;

        RenderPass(const RenderPass&) = delete;
        RenderPass& operator=(const RenderPass&) = delete;

        [[nodiscard]] VkRenderPass get() const { return renderPass; }

        RenderPass(RenderPass&& other) noexcept;
        RenderPass& operator=(RenderPass&& other) noexcept;

        static std::expected<RenderPass, LSIM::Error> create(VkDevice device, std::span<const AttachmentDescriptor> attachments, std::span<const VkSubpassDependency> dependencies);

        void destroy();

        ~RenderPass();
};

#endif //LSIM_RENDERPASS_H
