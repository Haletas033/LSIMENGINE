#include "vk/context.h"

#include <cstring>
#include <iostream>
#include <vector>

#define GLFW_INCLUDE_VULKAN

#include <GLFW/glfw3.h>

#include "resources/resourceManager.h"
#include "scene/camera.h"
#include "vk/attachment.h"
#include "vk/device.h"
#include "vk/vk.h"

Context::Context(Context&& other) noexcept
        : instance(other.instance),
          debugMessenger(other.debugMessenger),
          surface(other.surface),
          device(std::move(other.device)),
          swapchain(std::move(other.swapchain)),
          attachments(std::move(other.attachments)),

          gbufferRenderPass(std::move(other.gbufferRenderPass)),
          gbufferFramebuffers(std::move(other.gbufferFramebuffers)),
          gbufferPipeline(std::move(other.gbufferPipeline)),

          lightingRenderPass(std::move(other.lightingRenderPass)),
          lightingFramebuffers(std::move(other.lightingFramebuffers)),
          lightingPipeline(std::move(other.lightingPipeline)),
          lightingDescriptorSet(std::move(other.lightingDescriptorSet)),

          command(std::move(other.command)),
          sampler(other.sampler),
          currentFrame(other.currentFrame),
          imagesInFlight(std::move(other.imagesInFlight))
{
        ResourceManager::setDevice(&device);
        ResourceManager::setCommand(&command);

        other.instance = VK_NULL_HANDLE;
        other.debugMessenger = VK_NULL_HANDLE;
        other.surface = VK_NULL_HANDLE;
        other.sampler = VK_NULL_HANDLE;
        other.currentFrame = {};
}

Context& Context::operator=(Context&& other) noexcept {
        if (this == &other)
                return *this;

        destroy();

        instance = other.instance;
        debugMessenger = other.debugMessenger;
        surface = other.surface;
        device = std::move(other.device);

        ResourceManager::setDevice(&device);
        ResourceManager::setCommand(&command);

        swapchain = std::move(other.swapchain);
        attachments = std::move(other.attachments);

        gbufferRenderPass = std::move(other.gbufferRenderPass);
        gbufferFramebuffers = std::move(other.gbufferFramebuffers);
        gbufferPipeline = std::move(other.gbufferPipeline);

        lightingRenderPass = std::move(other.lightingRenderPass);
        lightingFramebuffers = std::move(other.lightingFramebuffers);
        lightingPipeline = std::move(other.lightingPipeline);
        lightingDescriptorSet = std::move(other.lightingDescriptorSet);

        command = std::move(other.command);
        sampler = other.sampler;

        currentFrame = other.currentFrame;
        imagesInFlight = std::move(other.imagesInFlight);

        other.instance = VK_NULL_HANDLE;
        other.debugMessenger = VK_NULL_HANDLE;
        other.surface = VK_NULL_HANDLE;
        other.sampler = VK_NULL_HANDLE;
        other.currentFrame = {};

        return *this;
}

VKAPI_ATTR VkBool32 VKAPI_CALL Context::debugCallback(
        VkDebugUtilsMessageSeverityFlagBitsEXT messageSeverity,
        VkDebugUtilsMessageTypeFlagsEXT messageType,
        const VkDebugUtilsMessengerCallbackDataEXT* pCallbackData,
        void* pUserData
) {
        std::cerr << "[Vulkan] " << pCallbackData->pMessage << '\n';
        return VK_FALSE;
}

std::expected<std::vector<const char *>, LSIM::Error> Context::getExtensions() {
        uint32_t extensionCount{};
        const char** glfwExtensions = glfwGetRequiredInstanceExtensions(&extensionCount);

        if (glfwExtensions == nullptr) {
                std::cerr << "FATAL: GLFW_GET_EXTENSIONS_FAILURE\n";
                return {
                        std::unexpected(
                                LSIM::Error{
                                        LSIM::ErrorCode::GLFW_GET_EXTENSIONS_FAILURE,
                                        LSIM::FatalityLevel::FATAL
                                }
                        )
                };
        }

        std::vector<const char*> extensions;
        extensions.reserve(extensionCount);

        for (uint32_t i = 0; i < extensionCount; ++i) {
                extensions.emplace_back(glfwExtensions[i]);
        }

        #ifndef NDEBUG
        extensions.push_back(VK_EXT_DEBUG_UTILS_EXTENSION_NAME);
        #endif

        return {extensions};
}

std::expected<VkInstance, LSIM::Error> Context::createInstance() {
        VkInstance instance = VK_NULL_HANDLE;

        VkApplicationInfo appInfo{};
        appInfo.sType = VK_STRUCTURE_TYPE_APPLICATION_INFO;
        appInfo.pApplicationName = APPLICATION_NAME;
        appInfo.applicationVersion = APPLICATION_VERSION;
        appInfo.pEngineName = ENGINE_NAME;
        appInfo.engineVersion = ENGINE_VERSION;
        appInfo.apiVersion = VK_API_VERSION_1_3;

        VkInstanceCreateInfo createInfo{};
        createInfo.sType = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO;
        createInfo.pApplicationInfo = &appInfo;
        auto extension = getExtensions();
        if (!extension) return {std::unexpected(extension.error())};

        createInfo.enabledExtensionCount = extension->size();
        createInfo.ppEnabledExtensionNames = extension->data();

        uint32_t layerCount{};
        vkEnumerateInstanceLayerProperties(&layerCount, nullptr);
        std::vector<VkLayerProperties> layers{};
        layers.resize(layerCount);
        vkEnumerateInstanceLayerProperties(&layerCount, layers.data());

        #ifndef NDEBUG
        bool foundValidationLayers = false;
        for (const auto& layer : layers) {
                if (std::strcmp(layer.layerName, "VK_LAYER_KHRONOS_validation") == 0) foundValidationLayers = true;
        }

        if (!foundValidationLayers) {
                std::cerr << "WARNING: VK_VALIDATION_LAYERS_MISSING\n";
        } else {
                createInfo.enabledLayerCount = 1;
                createInfo.ppEnabledLayerNames = VK_VALIDATION_LAYERS;
        }
        #endif

        if (vkCreateInstance(&createInfo, nullptr, &instance) != VK_SUCCESS) {
                std::cerr << "FATAL: VK_INSTANCE_CREATION_FAILURE\n";
                return {
                        std::unexpected(
                                LSIM::Error{
                                        LSIM::ErrorCode::VK_INSTANCE_CREATION_FAILURE,
                                        LSIM::FatalityLevel::FATAL
                                }
                        )
                };
        }

        return {instance};
}

std::expected<VkDebugUtilsMessengerEXT, LSIM::Error> Context::createDebugMessenger(const VkInstance& instance) {
        VkDebugUtilsMessengerEXT debugMessenger{};

        auto debugMessengerFP = reinterpret_cast<PFN_vkCreateDebugUtilsMessengerEXT>(
                vkGetInstanceProcAddr(instance, "vkCreateDebugUtilsMessengerEXT")
        );

        if (debugMessengerFP == nullptr) {
                return std::unexpected(
                        LSIM::Error{
                                LSIM::ErrorCode::VK_DEBUG_MESSENGER_FUNCTION_POINTER_MISSING,
                                LSIM::FatalityLevel::FATAL
                        }
                );
        }

        VkDebugUtilsMessengerCreateInfoEXT createInfo{};
        createInfo.sType = VK_STRUCTURE_TYPE_DEBUG_UTILS_MESSENGER_CREATE_INFO_EXT;
        createInfo.messageSeverity =
                VK_DEBUG_UTILS_MESSAGE_SEVERITY_INFO_BIT_EXT |
                VK_DEBUG_UTILS_MESSAGE_SEVERITY_WARNING_BIT_EXT |
                VK_DEBUG_UTILS_MESSAGE_SEVERITY_ERROR_BIT_EXT
        ;

        createInfo.messageType =
                VK_DEBUG_UTILS_MESSAGE_TYPE_GENERAL_BIT_EXT |
                VK_DEBUG_UTILS_MESSAGE_TYPE_VALIDATION_BIT_EXT |
                VK_DEBUG_UTILS_MESSAGE_TYPE_PERFORMANCE_BIT_EXT
        ;

        createInfo.pfnUserCallback = debugCallback;

        const VkResult result = debugMessengerFP(
                instance,
                &createInfo,
                nullptr,
                &debugMessenger
        );

        if (result != VK_SUCCESS) {
                return std::unexpected(
                        LSIM::Error{
                                LSIM::ErrorCode::VK_DEBUG_MESSENGER_CREATION_FAILURE,
                                LSIM::FatalityLevel::FATAL
                        }
                );
        }

        return debugMessenger;
}

void Context::destroyDebugMessenger() {
        if (debugMessenger == VK_NULL_HANDLE)
                return;

        const auto destroyDebugMessengerFP =
                reinterpret_cast<PFN_vkDestroyDebugUtilsMessengerEXT>(
                vkGetInstanceProcAddr(instance, "vkDestroyDebugUtilsMessengerEXT")
        );

        if (destroyDebugMessengerFP != nullptr) {
                destroyDebugMessengerFP(instance, debugMessenger, nullptr);
        }

        debugMessenger = VK_NULL_HANDLE;
}

std::expected<Context, LSIM::Error> Context::createBase(GLFWwindow* window) {
        Context context{};

        auto instance = createInstance();
        if (!instance) return {std::unexpected(instance.error())};
        context.instance = instance.value();

#ifndef NDEBUG
        auto debugMessenger = createDebugMessenger(context.instance);
        if (!debugMessenger) return std::unexpected(debugMessenger.error());
        context.debugMessenger = debugMessenger.value();
#endif

        if (const VkResult result = glfwCreateWindowSurface(context.instance, window, nullptr, &context.surface); result != VK_SUCCESS) {
                return std::unexpected(
                        LSIM::Error{
                                LSIM::ErrorCode::VK_SURFACE_CREATION_FAILURE,
                                LSIM::FatalityLevel::FATAL
                        }
                );
        }

        if (auto device = Device::create(context.instance, context.surface); !device)
                return std::unexpected(device.error());
        else
                context.device = std::move(*device);

        ResourceManager::setDevice(&context.device);
        LSIM_CHECK(ResourceManager::init());

        return context;
}

std::expected<void, LSIM::Error> Context::initializeRenderer(GLFWwindow* window, Camera& camera) {
        auto swapchainRes = Swapchain::create(
                window,
                surface,
                device.getDevice(),
                device
        );
        if (!swapchainRes)
                return std::unexpected(swapchainRes.error());
        swapchain = std::move(*swapchainRes);
        imagesInFlight.resize(
            swapchain.getImagesViews().size(),
            VK_NULL_HANDLE
        );

        const auto extent = swapchain.getExtent();

        auto depthFormat =
        Attachment::getOptimalDepthBufferFormat(device.getDevice());

        if (!depthFormat) return std::unexpected(depthFormat.error());

        for (uint32_t frame = 0; frame < 2; ++frame) {
                // Albedo
                auto albedoAttachment = Attachment::create(
                        device,
                        VK_FORMAT_R8G8B8A8_UNORM,
                        extent,
                        VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_SAMPLED_BIT,
                        VK_IMAGE_ASPECT_COLOR_BIT
                );

                if (!albedoAttachment)
                        return std::unexpected(albedoAttachment.error());

                attachments.push_back(std::move(*albedoAttachment));

                // Normal
                auto normalAttachment = Attachment::create(
                        device,
                        VK_FORMAT_R16G16B16A16_SFLOAT,
                        extent,
                        VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_SAMPLED_BIT,
                        VK_IMAGE_ASPECT_COLOR_BIT
                );

                if (!normalAttachment)
                        return std::unexpected(normalAttachment.error());

                attachments.push_back(std::move(*normalAttachment));

                // Emissive
                auto emissiveAttachment = Attachment::create(
                        device,
                        VK_FORMAT_R8G8B8A8_UNORM,
                        extent,
                        VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_SAMPLED_BIT,
                        VK_IMAGE_ASPECT_COLOR_BIT
                );

                if (!emissiveAttachment)
                        return std::unexpected(emissiveAttachment.error());

                attachments.push_back(std::move(*emissiveAttachment));

                // Depth
                auto depthAttachment = Attachment::create(
                        device,
                        *depthFormat,
                        extent,
                        VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT | VK_IMAGE_USAGE_SAMPLED_BIT,
                        VK_IMAGE_ASPECT_DEPTH_BIT
                );

                if (!depthAttachment)
                        return std::unexpected(depthAttachment.error());

                attachments.push_back(std::move(*depthAttachment));
        }

        RenderPass::AttachmentDescriptor colorDescriptor {
                .format = VK_FORMAT_R8G8B8A8_UNORM,
                .loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR,
                .storeOp = VK_ATTACHMENT_STORE_OP_STORE,
                .initialLayout = VK_IMAGE_LAYOUT_UNDEFINED,
                .finalLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
                .isDepth = false
        };

        RenderPass::AttachmentDescriptor normalDescriptor {
                .format = VK_FORMAT_R16G16B16A16_SFLOAT,
                .loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR,
                .storeOp = VK_ATTACHMENT_STORE_OP_STORE,
                .initialLayout = VK_IMAGE_LAYOUT_UNDEFINED,
                .finalLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
                .isDepth = false
        };

        RenderPass::AttachmentDescriptor emissiveDescriptor {
                .format = VK_FORMAT_R8G8B8A8_UNORM,
                .loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR,
                .storeOp = VK_ATTACHMENT_STORE_OP_STORE,
                .initialLayout = VK_IMAGE_LAYOUT_UNDEFINED,
                .finalLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
                .isDepth = false
        };

        RenderPass::AttachmentDescriptor depthDescriptor {
                .format = attachments[3].getFormat(),
                .loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR,
                .storeOp = VK_ATTACHMENT_STORE_OP_STORE,
                .initialLayout = VK_IMAGE_LAYOUT_UNDEFINED,
                .finalLayout = VK_IMAGE_LAYOUT_DEPTH_STENCIL_READ_ONLY_OPTIMAL,
                .isDepth = true
        };

        std::array descriptors{colorDescriptor, normalDescriptor, emissiveDescriptor, depthDescriptor};

        std::array<VkSubpassDependency, 3> gbufferDependencies{};
        constexpr VkSubpassDependency colorDependency {
                .srcSubpass = VK_SUBPASS_EXTERNAL,
                .dstSubpass = 0,
                .srcStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT,
                .dstStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT,
                .srcAccessMask = 0,
                .dstAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT,
                .dependencyFlags = 0
        };
        gbufferDependencies[0] = colorDependency;

        constexpr VkSubpassDependency depthDependency {
                .srcSubpass = VK_SUBPASS_EXTERNAL,
                .dstSubpass = 0,
                .srcStageMask = VK_PIPELINE_STAGE_EARLY_FRAGMENT_TESTS_BIT | VK_PIPELINE_STAGE_LATE_FRAGMENT_TESTS_BIT,
                .dstStageMask = VK_PIPELINE_STAGE_EARLY_FRAGMENT_TESTS_BIT | VK_PIPELINE_STAGE_LATE_FRAGMENT_TESTS_BIT,
                .srcAccessMask = VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT,
                .dstAccessMask = VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT | VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_READ_BIT,
                .dependencyFlags = 0
        };
        gbufferDependencies[1] = depthDependency;

        VkSubpassDependency gbufferToLightingDependency{
                .srcSubpass = 0,
                .dstSubpass = VK_SUBPASS_EXTERNAL,
                .srcStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT |
                                VK_PIPELINE_STAGE_EARLY_FRAGMENT_TESTS_BIT |
                                VK_PIPELINE_STAGE_LATE_FRAGMENT_TESTS_BIT,

                .dstStageMask = VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT,

                .srcAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT |
                                 VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT,

                .dstAccessMask = VK_ACCESS_SHADER_READ_BIT,
                .dependencyFlags = VK_DEPENDENCY_BY_REGION_BIT
        };
        gbufferDependencies[2] = gbufferToLightingDependency;

        auto renderPass = RenderPass::create(
                device.getLogicalDevice(),
                descriptors, gbufferDependencies
        );

        if (!renderPass)
                return std::unexpected(renderPass.error());
        gbufferRenderPass = std::move(*renderPass);

        gbufferFramebuffers.reserve(2);
        for (uint32_t frame = 0; frame < 2; ++frame) {
                const uint32_t base = frame * 4;
                auto framebuffer = Framebuffer::create(
                        device.getLogicalDevice(),
                        gbufferRenderPass,
                        {
                                attachments[base + 0].getView(),
                                attachments[base + 1].getView(),
                                attachments[base + 2].getView(),
                                attachments[base + 3].getView()
                        },
                        swapchain.getExtent()
                );

                if (!framebuffer)
                        return std::unexpected(framebuffer.error());
                gbufferFramebuffers.push_back(std::move(*framebuffer));
        }

        VkSamplerCreateInfo samplerCreateInfo{
                .sType = VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO,
                .magFilter = VK_FILTER_NEAREST,
                .minFilter = VK_FILTER_NEAREST,
                .mipmapMode = VK_SAMPLER_MIPMAP_MODE_NEAREST,
                .addressModeU = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE,
                .addressModeV = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE,
                .addressModeW = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE,
                .anisotropyEnable = VK_FALSE,
                .minLod = 0.f,
                .maxLod = 0.f,
        };

        VK_CHECK(
                vkCreateSampler(
                        device.getLogicalDevice(),
                        &samplerCreateInfo,
                        nullptr,
                        &sampler
                ),
                LSIM::ErrorCode::VK_CREATE_SAMPLER_FAILURE
        );

        ShaderStage vertex {
                "shaders/gbuffer.vert.spv",
                VK_SHADER_STAGE_VERTEX_BIT
        };

        ShaderStage fragment {
                "shaders/gbuffer.frag.spv",
                VK_SHADER_STAGE_FRAGMENT_BIT
        };

        PipelineConfig config {};

        auto gbufferPipelineRes = Pipeline::create(
                device.getLogicalDevice(),
                swapchain.getExtent(),
                gbufferRenderPass.get(),
                {vertex, fragment},
        {camera.getDescriptorSet().getLayout(), ResourceManager::getBindlessLayout()},
                config
        );
        if (!gbufferPipelineRes)
                return std::unexpected(gbufferPipelineRes.error());
        gbufferPipeline = std::move(*gbufferPipelineRes);

        // Lighting
        RenderPass::AttachmentDescriptor presentDescriptor{
                .format = swapchain.getImageFormat(),
                .loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR,
                .storeOp = VK_ATTACHMENT_STORE_OP_STORE,
                .initialLayout = VK_IMAGE_LAYOUT_UNDEFINED,
                .finalLayout = VK_IMAGE_LAYOUT_PRESENT_SRC_KHR,
                .isDepth = false
        };

        std::array lightingDescriptors = {presentDescriptor};

        std::array lightingDependencies{
                VkSubpassDependency{
                        .srcSubpass = VK_SUBPASS_EXTERNAL,
                        .dstSubpass = 0,
                        .srcStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT,
                        .dstStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT,
                        .srcAccessMask = 0,
                        .dstAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT,
                        .dependencyFlags = 0
                }
        };

        auto lightingRenderPassRes = RenderPass::create(
                device.getLogicalDevice(),
                lightingDescriptors,
                lightingDependencies
        );

        if (!lightingRenderPassRes)
                return std::unexpected(lightingRenderPassRes.error());
        lightingRenderPass = std::move(*lightingRenderPassRes);

        for (const auto imageView : swapchain.getImagesViews()) {
                auto framebuffer = Framebuffer::create(
                        device.getLogicalDevice(),
                        lightingRenderPass,
                        {imageView},
                        swapchain.getExtent()
                );

                if (!framebuffer)
                        return std::unexpected(framebuffer.error());

                lightingFramebuffers.push_back(std::move(*framebuffer));
        }

        std::array lightingBindings{
                DescriptorSet::BindingDescriptor{0, VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, VK_SHADER_STAGE_FRAGMENT_BIT},
                DescriptorSet::BindingDescriptor{1, VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, VK_SHADER_STAGE_FRAGMENT_BIT},
                DescriptorSet::BindingDescriptor{2, VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, VK_SHADER_STAGE_FRAGMENT_BIT},
                DescriptorSet::BindingDescriptor{3, VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, VK_SHADER_STAGE_FRAGMENT_BIT},
                DescriptorSet::BindingDescriptor{4, VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, VK_SHADER_STAGE_FRAGMENT_BIT}
        };

        auto makeInfo = [&](const uint32_t index, const VkImageLayout layout) {
                return VkDescriptorImageInfo{
                        .sampler = sampler,
                        .imageView = attachments[index].getView(),
                        .imageLayout = layout
                };
        };

        constexpr uint32_t frameOffset = 4;
        auto albedoInfo0 = makeInfo(0, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
        auto albedoInfo1 = makeInfo(frameOffset + 0, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);

        auto normalInfo0 = makeInfo(1, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
        auto normalInfo1 = makeInfo(frameOffset + 1, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);

        auto emissiveInfo0 = makeInfo(2, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
        auto emissiveInfo1 = makeInfo(frameOffset + 2, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);

        auto depthInfo0 = makeInfo(3, VK_IMAGE_LAYOUT_DEPTH_STENCIL_READ_ONLY_OPTIMAL);
        auto depthInfo1 = makeInfo(frameOffset + 3, VK_IMAGE_LAYOUT_DEPTH_STENCIL_READ_ONLY_OPTIMAL);


        VkDescriptorBufferInfo cameraBufferInfo0{
                .buffer = camera.perFrameUBOs[0].getBuffer(),
                .offset = 0,
                .range = sizeof(CameraUBO)
        };
        VkDescriptorBufferInfo cameraBufferInfo1{
                .buffer = camera.perFrameUBOs[1].getBuffer(),
                .offset = 0,
                .range = sizeof(CameraUBO)
        };

        DescriptorSet::WriteDescriptor cameraWrite0{
                .binding = 0,
                .type = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER,
                .info = cameraBufferInfo0
        };
        DescriptorSet::WriteDescriptor cameraWrite1{
                .binding = 0,
                .type = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER,
                .info = cameraBufferInfo1
        };

        DescriptorSet::WriteDescriptor albedoWrite0{ .binding = 1, .type = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, .info = albedoInfo0 };
        DescriptorSet::WriteDescriptor albedoWrite1{ .binding = 1, .type = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, .info = albedoInfo1 };

        DescriptorSet::WriteDescriptor normalWrite0{ .binding = 2, .type = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, .info = normalInfo0 };
        DescriptorSet::WriteDescriptor normalWrite1{ .binding = 2, .type = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, .info = normalInfo1 };

        DescriptorSet::WriteDescriptor emissiveWrite0{ .binding = 3, .type = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, .info = emissiveInfo0 };
        DescriptorSet::WriteDescriptor emissiveWrite1{ .binding = 3, .type = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, .info = emissiveInfo1 };

        DescriptorSet::WriteDescriptor depthWrite0{ .binding = 4, .type = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, .info = depthInfo0 };
        DescriptorSet::WriteDescriptor depthWrite1{ .binding = 4, .type = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, .info = depthInfo1 };


        std::array lightingFrame0Writes{cameraWrite0, albedoWrite0, normalWrite0, emissiveWrite0, depthWrite0};
        std::array lightingFrame1Writes{cameraWrite1, albedoWrite1, normalWrite1, emissiveWrite1, depthWrite1};

        auto lightingDescriptorSetRes = DescriptorSet::create(
                device.getLogicalDevice(),
                lightingBindings,
                {lightingFrame0Writes, lightingFrame1Writes}
        );

        if (!lightingDescriptorSetRes)
                return std::unexpected(lightingDescriptorSetRes.error());

        lightingDescriptorSet = std::move(*lightingDescriptorSetRes);

        ShaderStage lightingVertex {
                "shaders/lighting.vert.spv",
                VK_SHADER_STAGE_VERTEX_BIT
        };

        ShaderStage lightingFragment {
                "shaders/lighting.frag.spv",
                VK_SHADER_STAGE_FRAGMENT_BIT
        };

        PipelineConfig lightingConfig {};
        lightingConfig.cullModeFlags = VK_CULL_MODE_NONE;
        lightingConfig.fullscreen = true;
        lightingConfig.colorAttachmentCount = 1;
        lightingConfig.depthTest = false;
        lightingConfig.depthWrite = false;

        auto lightingPipelineRes = Pipeline::create(
                device.getLogicalDevice(),
                swapchain.getExtent(),
                lightingRenderPass.get(),
                {lightingVertex, lightingFragment},
                {lightingDescriptorSet.getLayout()},
                lightingConfig
        );

        if (!lightingPipelineRes)
                return std::unexpected(lightingPipelineRes.error());
        lightingPipeline = std::move(*lightingPipelineRes);


        auto commandRes = Command::create(device, swapchain.getImagesViews().size());
        if (!commandRes)
                return std::unexpected(commandRes.error());
        command = std::move(*commandRes);

        ResourceManager::setCommand(&command);

        return {};
}

std::expected<std::pair<VkCommandBuffer, uint32_t>, LSIM::Error> Context::beginFrame() {
        const auto& logicalDevice = device.getLogicalDevice();
        const auto& imageAvailableSemaphores = command.getImageAvailableSemaphores();
        const auto& fences = command.getInFlightFences();

        vkWaitForFences(
                logicalDevice,
                1,
                &fences[currentFrame],
                VK_TRUE,
                UINT64_MAX
        );

        uint32_t imageIndex{};
        vkAcquireNextImageKHR(
                logicalDevice,
                swapchain.getSwapchain(),
                UINT64_MAX,
                imageAvailableSemaphores[currentFrame],
                VK_NULL_HANDLE,
                &imageIndex
        );

        if (imagesInFlight[imageIndex] != VK_NULL_HANDLE) {
                vkWaitForFences(
                    logicalDevice,
                    1,
                    &imagesInFlight[imageIndex],
                    VK_TRUE,
                    UINT64_MAX
                );
        }

        imagesInFlight[imageIndex] = fences[currentFrame];

        vkResetFences(
            logicalDevice,
            1,
            &fences[currentFrame]
        );

        vkResetCommandBuffer(
                command.getBuffers()[currentFrame],
                0
        );

        constexpr VkCommandBufferBeginInfo commandBufferBeginInfo{
                .sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO,
        };
        vkBeginCommandBuffer(
                command.getBuffers()[currentFrame],
                &commandBufferBeginInfo
        );

        return std::make_pair(command.getBuffers()[currentFrame], imageIndex);
}

void Context::endFrame(const uint32_t imageIndex) {
        const auto& buffers = command.getBuffers();
        const auto& imageAvailableSemaphores = command.getImageAvailableSemaphores();
        const auto& renderFinishedSemaphores = command.getRenderFinishedSemaphores();
        const auto& fences = command.getInFlightFences();

        vkEndCommandBuffer(command.getBuffers()[currentFrame]);

        const VkSubmitInfo submitInfo{
                .sType = VK_STRUCTURE_TYPE_SUBMIT_INFO,
                .waitSemaphoreCount = 1,
                .pWaitSemaphores = &imageAvailableSemaphores[currentFrame],
                .pWaitDstStageMask = WAIT_STAGES,
                .commandBufferCount = 1,
                .pCommandBuffers = &buffers[currentFrame],
                .signalSemaphoreCount = 1,
                .pSignalSemaphores = &renderFinishedSemaphores[imageIndex]
        };

        vkQueueSubmit(
                device.getGraphicsQueue(),
                1,
                &submitInfo,
                fences[currentFrame]
        );

        const VkPresentInfoKHR presentInfo{
                .sType = VK_STRUCTURE_TYPE_PRESENT_INFO_KHR,
                .waitSemaphoreCount = 1,
                .pWaitSemaphores = &renderFinishedSemaphores[imageIndex],
                .swapchainCount = 1,
                .pSwapchains = &swapchain.getSwapchain(),
                .pImageIndices = &imageIndex
        };

        vkQueuePresentKHR(
                device.getPresentQueue(),
                &presentInfo
        );

        currentFrame = (currentFrame + 1) % 2;
}

void Context::destroy() {
        if (device.getLogicalDevice() != VK_NULL_HANDLE) {
                vkDeviceWaitIdle(device.getLogicalDevice());
        }

        imagesInFlight.clear();

        if (sampler != VK_NULL_HANDLE) {
                vkDestroySampler(device.getLogicalDevice(), sampler, nullptr);
                sampler = VK_NULL_HANDLE;
        }

        command = {};

        lightingPipeline = {};
        lightingFramebuffers.clear();
        lightingRenderPass = {};
        lightingDescriptorSet = {};

        gbufferPipeline = {};
        gbufferFramebuffers.clear();
        gbufferRenderPass = {};

        attachments.clear();
        swapchain = {};

        device = {};

        if (surface != VK_NULL_HANDLE) {
                vkDestroySurfaceKHR(instance, surface, nullptr);
                surface = VK_NULL_HANDLE;
        }

        destroyDebugMessenger();

        if (instance != VK_NULL_HANDLE) {
                vkDestroyInstance(instance, nullptr);
                instance = VK_NULL_HANDLE;
        }

        currentFrame = {};
}

Context::~Context() {
        destroy();
}