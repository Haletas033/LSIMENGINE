#include <rendering/renderSystem.h>

#include "editor/editorGUI.h"
#include "geometry/transform.h"
#include "rendering/material.h"
#include "rendering/meshRenderer.h"
#include "resources/resourceManager.h"
#include "vk/context.h"

void RenderSystem::update(Context& context, Registry &registry, float deltaTime) {
        Defaults defaults = EngineContext::getDefaults();

        std::unordered_map<BatchKey, RenderBatch, BatchKeyHash> batches;

        for (const EntityHandle &e: registry.getAllAlive()) {
                if (!registry.hasComponent<MeshRenderer>(e)) continue;
                if (!registry.hasComponent<Transform>(e)) continue;
                if (!registry.hasComponent<Material>(e)) continue;

                const auto *transform = registry.getComponent<Transform>(e);
                const auto *meshRenderer = registry.getComponent<MeshRenderer>(e);
                auto *material = registry.getComponent<Material>(e);

                BatchKey key{
                        meshRenderer->meshHandle,
                        material
                };

                // auto &[instances] = batches[key];
                //
                // InstanceGPUData instance{};
                // instance.model = transform->getModelMatrix();
                // instance.normalMatrix =
                //                 glm::transpose(
                //                         glm::inverse(
                //                                 glm::mat3(instance.model)
                //                         )
                //                 );
                //
                // instances.push_back(instance);
        }

        std::vector<LightGPUData> lightDatas;
        lightDatas.reserve(EngineContext::getDefaults().MAX_LIGHTS);

        for (const EntityHandle &e: registry.getAllAlive()) {
                if (!registry.hasComponent<Light>(e)) continue;
                if (!registry.hasComponent<Transform>(e)) continue;

                const auto *transform = registry.getComponent<Transform>(e);
                const auto *light = registry.getComponent<Light>(e);

                LightGPUData lightData{
                        .lightColor = light->lightColor,
                        .position = glm::vec4(transform->getPosition(), 1),
                        .direction = glm::vec4(transform->getRotation() * glm::vec3(0, 0, -1), 0),
                        .params = glm::vec4(light->attenuationScale, light->intensity, glm::radians(light->spotAngle),
                                            static_cast<float>(static_cast<int>(light->type)))
                };

                if (lightDatas.size() < EngineContext::getDefaults().MAX_LIGHTS)
                        lightDatas.push_back(lightData);
        }

        auto frameData = context.beginFrame();
        if (!frameData) return;
        auto [buffer, frameIndex] = *frameData;

        camera.update(context.currentFrame);

        const VkRect2D rect = {.offset = {0, 0}, .extent = context.swapchain.getExtent()};

        std::array<VkClearValue, 4> clearValues{};

        clearValues[0].color.float32[0] = 0.0f;
        clearValues[0].color.float32[1] = 0.0f;
        clearValues[0].color.float32[2] = 0.0f;
        clearValues[0].color.float32[3] = 1.0f;

        clearValues[1].color.float32[0] = 0.0f;
        clearValues[1].color.float32[1] = 0.0f;
        clearValues[1].color.float32[2] = 0.0f;
        clearValues[1].color.float32[3] = 1.0f;

        clearValues[2].color.float32[0] = 0.0f;
        clearValues[2].color.float32[1] = 0.0f;
        clearValues[2].color.float32[2] = 0.0f;
        clearValues[2].color.float32[3] = 1.0f;

        clearValues[3].depthStencil.depth = 1.0f;
        clearValues[3].depthStencil.stencil = 0;

        const VkRenderPassBeginInfo gbufferRenderPassBeginInfo{
                .sType = VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO,
                .renderPass = context.gbufferRenderPass.get(),
                .framebuffer = context.gbufferFramebuffers[frameIndex].getFramebuffer(),
                .renderArea = rect,
                .clearValueCount = clearValues.size(),
                .pClearValues = clearValues.data()
        };

        vkCmdBeginRenderPass(
                context.command.getBuffers()[context.currentFrame],
                &gbufferRenderPassBeginInfo,
                VK_SUBPASS_CONTENTS_INLINE
        );

        vkCmdBindPipeline(
                context.command.getBuffers()[context.currentFrame],
                VK_PIPELINE_BIND_POINT_GRAPHICS,
                context.gbufferPipeline.getPipeline()
        );

        vkCmdBindDescriptorSets(
                context.command.getBuffers()[context.currentFrame],
                VK_PIPELINE_BIND_POINT_GRAPHICS,
                context.gbufferPipeline.getPipelineLayout(),
                0,
                1,
                &camera.getDescriptorSet().getSets()[context.currentFrame % 2],
                0,
                nullptr
        );

        vkCmdBindDescriptorSets(
                buffer,
                VK_PIPELINE_BIND_POINT_GRAPHICS,
                context.gbufferPipeline.getPipelineLayout(),
                1,
                1,
                &ResourceManager::getBindlessSet(),
                0,
                nullptr
        );

        const VkViewport viewport{
                .x = 0.0f,
                .y = 0.0f,
                .width = static_cast<float>(context.swapchain.getExtent().width),
                .height = static_cast<float>(context.swapchain.getExtent().height),
                .minDepth = 0.0f,
                .maxDepth = 1.0f
        };
        vkCmdSetViewport(
                context.command.getBuffers()[context.currentFrame],
                0,1,
                &viewport
        );

        const VkRect2D scissor{
                .offset = {0, 0},
                .extent = context.swapchain.getExtent()
        };
        vkCmdSetScissor(
                context.command.getBuffers()[context.currentFrame],
                0,
                1,
                &scissor
        );

        const VkBuffer vertexBuffers[] = { context.vertexBuffer.getBuffer() };

        constexpr VkDeviceSize offsets[] = {0};

        vkCmdBindVertexBuffers(
                context.command.getBuffers()[context.currentFrame],
                0,
                1,
                vertexBuffers,
                offsets
        );

        vkCmdBindIndexBuffer(
                context.command.getBuffers()[context.currentFrame],
                context.indexBuffer.getBuffer(),
                0,
                VK_INDEX_TYPE_UINT32
        );

        static float rotationAngle = 0.0f;

        rotationAngle += glm::radians(90.0f) * deltaTime;

        glm::mat4 identity(1.0f);
        identity = glm::rotate(identity, rotationAngle, glm::vec3(1, 1, 1));

        std::vector<uint8_t> zeroPushConstants(context.gbufferPipeline.getPushConstantSize(), 0);
        std::memcpy(zeroPushConstants.data(), glm::value_ptr(identity), 64);
        vkCmdPushConstants(
                buffer,
                context.gbufferPipeline.getPipelineLayout(),
                VK_SHADER_STAGE_ALL,
                0,
                zeroPushConstants.size(),
                zeroPushConstants.data()
        );

        vkCmdDrawIndexed(
                context.command.getBuffers()[context.currentFrame],
                context.indexCount,
                1,
                0,
                0,
                0
        );

        vkCmdEndRenderPass(context.command.getBuffers()[context.currentFrame]);

        for (auto &[key, batch]: batches) {
                Material *material = key.material;
                GPUMeshBuffer *mesh = meshPool.get(key.mesh);

                const Pipeline *shader = ResourceManager::getPipeline(material->getPipeline());
        }

        constexpr VkClearValue lightingClearValue{
                .color = {{0.0f, 0.0f, 0.0f, 1.0f}}
        };

        const VkRenderPassBeginInfo lightingRenderPassBeginInfo{
                .sType = VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO,
                .renderPass = context.lightingRenderPass.get(),
                .framebuffer = context.lightingFramebuffers[frameIndex].getFramebuffer(),
                .renderArea = rect,
                .clearValueCount = 1,
                .pClearValues = &lightingClearValue
        };

        vkCmdBeginRenderPass(
                context.command.getBuffers()[context.currentFrame],
                &lightingRenderPassBeginInfo,
                VK_SUBPASS_CONTENTS_INLINE
        );

        vkCmdBindPipeline(
                context.command.getBuffers()[context.currentFrame],
                VK_PIPELINE_BIND_POINT_GRAPHICS,
                context.lightingPipeline.getPipeline()
        );

        vkCmdBindDescriptorSets(
                context.command.getBuffers()[context.currentFrame],
                VK_PIPELINE_BIND_POINT_GRAPHICS,
                context.lightingPipeline.getPipelineLayout(),
                0,
                1,
                &context.lightingDescriptorSet.getSets()[context.currentFrame % 2],
                0,
                nullptr
        );

        vkCmdDraw(
                context.command.getBuffers()[context.currentFrame],
                3, 1, 0, 0
        );

        #ifndef GAME
                auto updateGUIRes = EditorGUI::updateGUI(context);
                if (!updateGUIRes) return;
        #endif

        vkCmdEndRenderPass(context.command.getBuffers()[context.currentFrame]);

        context.endFrame(frameIndex);
}
