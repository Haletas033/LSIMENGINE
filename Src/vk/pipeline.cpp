#include "vk/pipeline.h"

#include <filesystem>
#include <sstream>

#include "spirv_cross.hpp"
#include "utils/fileIO.h"
#include "vk/vk.h"


Pipeline::Pipeline(Pipeline&& other) noexcept
        : device(other.device),
          pipeline(other.pipeline),
          pipelineLayout(other.pipelineLayout),
          pushConstantPropertyOrder(std::move(other.pushConstantPropertyOrder)),
          pushConstantProperties(other.getPushConstantProperties()),
          pushConstantSize(other.pushConstantSize)
{
        other.device = VK_NULL_HANDLE;
        other.pipeline = VK_NULL_HANDLE;
        other.pipelineLayout = VK_NULL_HANDLE;
        other.pushConstantPropertyOrder.clear();
        other.pushConstantProperties.clear();
        other.pushConstantSize = 0;
}

Pipeline& Pipeline::operator=(Pipeline&& other) noexcept {
        if (this == &other)
                return *this;

        destroy();

        device = other.device;
        pipeline = other.pipeline;
        pipelineLayout = other.pipelineLayout;
        pushConstantPropertyOrder = std::move(other.getPushConstantPropertyOrder());
        pushConstantProperties = other.getPushConstantProperties();
        pushConstantSize = other.pushConstantSize;

        other.device = VK_NULL_HANDLE;
        other.pipeline = VK_NULL_HANDLE;
        other.pipelineLayout = VK_NULL_HANDLE;
        other.pushConstantPropertyOrder.clear();
        other.pushConstantProperties.clear();
        other.pushConstantSize = 0;

        return *this;
}

static std::expected<PropertyType, LSIM::Error> getPropertyType(const spirv_cross::SPIRType& type) {
        using namespace spirv_cross;

        switch (type.basetype) {
        case SPIRType::Int:
        case SPIRType::UInt:
                return PropertyType::INT;

        case SPIRType::Float:
                if (type.columns == 3)
                        return PropertyType::MAT3;

                if (type.columns == 4)
                        return PropertyType::MAT4;

                if (type.vecsize == 3)
                        return PropertyType::VEC3;

                if (type.vecsize == 4)
                        return PropertyType::VEC4;

                return PropertyType::FLOAT;

        default:
                return std::unexpected(
                        LSIM::Error{
                                LSIM::ErrorCode::VK_UNSUPPORTED_PUSH_CONSTANT_TYPE,
                                LSIM::FatalityLevel::FATAL
                        }
                );
        }
}

static PropertyInputType getInputType(const std::string& type) {
        if (type == "Slider") return PropertyInputType::SLIDER;
        if (type == "Color" || type == "Colour") return PropertyInputType::COLOR;
        if (type == "Check") return PropertyInputType::CHECK;
        return PropertyInputType::DEFAULT;
}

static void loadNamedProperties(PushConstantProperty& pcProperty, const std::vector<std::string>& properties, const size_t offset) {
        for (size_t i{offset}; i < properties.size(); ++i) {
                const auto& property = properties[i];
                const size_t pos = property.find('=');
                if (pos == std::string::npos) continue;

                const std::string key = property.substr(0, pos);
                const std::string value = property.substr(pos + 1);

                if (key == "min") { pcProperty.min = std::stof(value); continue; }
                if (key == "max") { pcProperty.max = std::stof(value); continue; }
        }
}

static std::unordered_map<std::string, PushConstantProperty> parseParams(const std::string& paramsPath) {
        std::unordered_map<std::string, PushConstantProperty> result{};
        auto buildProperties = [&result](const std::string& line) -> void {
                std::stringstream stream(line);
                std::string property;
                std::vector<std::string> properties;

                while (std::getline(stream, property, ':'))
                        properties.push_back(property);

                const auto name = properties[0];
                const auto type = properties[1];

                PushConstantProperty pcProperty{};
                pcProperty.inputType = getInputType(type);

                loadNamedProperties(pcProperty, properties, 2);

                result[name] = pcProperty;
        };

        std::ifstream params(paramsPath);
        if (!params.is_open()) return {};
        std::string line;

        while (std::getline(params, line)) buildProperties(line);
        return result;
}

std::expected<Pipeline, LSIM::Error> Pipeline::create(
        VkDevice device,
        VkExtent2D extent,
        VkRenderPass renderPass,
        const std::vector<ShaderStage>& shaderStages,
        const std::vector<VkDescriptorSetLayout>& descriptorSetLayouts,
        PipelineConfig config
) {
        Pipeline pipeline{};
        pipeline.device = device;

        std::vector<VkShaderModule> shaderModules{};
        shaderModules.reserve(shaderStages.size());
        std::vector<VkPipelineShaderStageCreateInfo> pipelineShaderStageCreateInfos{};
        pipelineShaderStageCreateInfos.reserve(shaderStages.size());
        for (const auto& [path, stage] : shaderStages) {
                std::string fileData = IO::GetFileContents(path);
                const auto data = reinterpret_cast<const uint32_t*>(fileData.data());

                VkShaderModuleCreateInfo shaderModuleCreateInfo{
                        .sType = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO,
                        .codeSize = fileData.size(),
                        .pCode = data
                };

                VkShaderModule shaderModule{};
                VK_CHECK(
                        vkCreateShaderModule(device, &shaderModuleCreateInfo, nullptr, &shaderModule),
                        LSIM::ErrorCode::VK_CREATE_SHADER_MODULE_FAILURE
                );

                const auto* words = reinterpret_cast<const uint32_t*>(fileData.data());
                const size_t wordCount = fileData.size() / sizeof(uint32_t);
                spirv_cross::Compiler compiler(words, wordCount);

                std::string params =
                        (std::filesystem::path("params") /
                        std::filesystem::path(path).filename())
                        .replace_extension(".params")
                        .string();

                auto pushConstantProperties = parseParams(params);
                for (const auto& pushConstantBuffer : compiler.get_shader_resources().push_constant_buffers) {
                        const spirv_cross::SPIRType& type = compiler.get_type(pushConstantBuffer.base_type_id);
                        for (uint32_t i = 0; i < type.member_types.size(); i++) {
                                const std::string& name = compiler.get_member_name(type.self, i);
                                size_t offset = compiler.type_struct_member_offset(type, i);
                                size_t size = compiler.get_declared_struct_member_size(type, i);

                                const auto& memberType = compiler.get_type(type.member_types[i]);
                                const auto propertyType = getPropertyType(memberType);
                                if (!propertyType) return std::unexpected(propertyType.error());

                                PushConstantProperty property = pushConstantProperties[name];

                                // Set flags
                                auto flags = PropertyFlags::NONE;
                                if (name.ends_with('_')) flags |= PropertyFlags::HIDDEN | PropertyFlags::INTERNAL;
                                else if (name.starts_with('_')) flags |= PropertyFlags::HIDDEN | PropertyFlags::PADDING;

                                property.offset = offset;
                                property.type = *propertyType;
                                property.flags = flags;

                                pipeline.pushConstantProperties[name] = property;
                                pipeline.pushConstantPropertyOrder.push_back(name);

                                pipeline.pushConstantSize = std::max(pipeline.pushConstantSize, static_cast<uint32_t>(offset + size));
                        }
                }

                VkPipelineShaderStageCreateInfo pipelineShaderStageCreateInfo{
                        .sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO,
                        .stage = stage,
                        .module = shaderModule,
                        .pName = "main",
                };

                shaderModules.push_back(shaderModule);
                pipelineShaderStageCreateInfos.push_back(pipelineShaderStageCreateInfo);
        }

        VkVertexInputBindingDescription vertexInputBindingDescription{
                .binding = 0,
                .stride = sizeof(Vertex),
                .inputRate = VK_VERTEX_INPUT_RATE_VERTEX
        };

        std::array<VkVertexInputAttributeDescription, 4> vkVertexInputAttributeDescriptions{};

        VkVertexInputAttributeDescription positionAttributeDescription{
                .location = 0,
                .binding = 0,
                .format = VK_FORMAT_R32G32B32_SFLOAT,
                .offset = offsetof(Vertex, position)
        };

        VkVertexInputAttributeDescription normalAttributeDescription{
                .location = 1,
                .binding = 0,
                .format = VK_FORMAT_R32G32B32_SFLOAT,
                .offset = offsetof(Vertex, normal)
        };

        VkVertexInputAttributeDescription tangentAttributeDescription{
                .location = 2,
                .binding = 0,
                .format = VK_FORMAT_R32G32B32A32_SFLOAT,
                .offset = offsetof(Vertex, tangent)
        };

        VkVertexInputAttributeDescription UVAttributeDescription{
                .location = 3,
                .binding = 0,
                .format = VK_FORMAT_R32G32_SFLOAT,
                .offset = offsetof(Vertex, uv)
        };

        vkVertexInputAttributeDescriptions[0] = positionAttributeDescription;
        vkVertexInputAttributeDescriptions[1] = normalAttributeDescription;
        vkVertexInputAttributeDescriptions[2] = tangentAttributeDescription;
        vkVertexInputAttributeDescriptions[3] = UVAttributeDescription;

        VkPipelineVertexInputStateCreateInfo
                pipelineVertexInputStateCreateInfo{
                        .sType = VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO,
                        .vertexBindingDescriptionCount = config.fullscreen ? 0u : 1u,
                        .pVertexBindingDescriptions = config.fullscreen ? nullptr : &vertexInputBindingDescription,
                        .vertexAttributeDescriptionCount = config.fullscreen ? 0u : static_cast<uint32_t>(vkVertexInputAttributeDescriptions.size()),
                        .pVertexAttributeDescriptions = config.fullscreen ? nullptr : vkVertexInputAttributeDescriptions.data()
                };

        VkPipelineInputAssemblyStateCreateInfo pipelineInputAssemblyStateCreateInfo{
                .sType = VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO,
                .topology = config.primitiveTopology,
                .primitiveRestartEnable = VK_FALSE
        };

        std::vector dynamicStates{
                VK_DYNAMIC_STATE_VIEWPORT,
                VK_DYNAMIC_STATE_SCISSOR
        };

        VkPipelineDynamicStateCreateInfo pipelineDynamicStateCreateInfo{
                .sType = VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO,
                .dynamicStateCount = static_cast<uint32_t>(dynamicStates.size()),
                .pDynamicStates = dynamicStates.data()
        };

        VkPipelineViewportStateCreateInfo pipelineViewportStateCreateInfo{
                .sType = VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO,
                .viewportCount = 1,
                .scissorCount = 1
        };

        VkPipelineRasterizationStateCreateInfo pipelineRasterizationStateCreateInfo{
                .sType = VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO,
                .depthClampEnable = VK_FALSE,
                .rasterizerDiscardEnable = VK_FALSE,
                .polygonMode = config.polygonMode,
                .cullMode = config.cullModeFlags,
                .frontFace = config.frontFace,
                .depthBiasEnable = VK_FALSE,
                .lineWidth = 1.0f
        };

        VkPipelineMultisampleStateCreateInfo pipelineMultisampleStateCreateInfo{
                .sType = VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO,
                .rasterizationSamples = config.sampleCountFlagBits,
                .sampleShadingEnable = VK_FALSE,
        };

        VkPipelineDepthStencilStateCreateInfo pipelineDepthStencilStateCreateInfo{
                .sType = VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO,
                .depthTestEnable = config.depthTest,
                .depthWriteEnable = config.depthWrite,
                .depthCompareOp = config.depthCompareOp,
                .depthBoundsTestEnable = VK_FALSE,
                .stencilTestEnable = VK_FALSE,
        };


        std::vector<VkPipelineColorBlendAttachmentState> pipelineColorBlendAttachmentStates(config.colorAttachmentCount);

        for (auto& attachment : pipelineColorBlendAttachmentStates) {
                switch (config.blendFactor) {
                case BlendFactor::OPAQUE:
                        attachment.blendEnable = VK_FALSE;
                        break;

                case BlendFactor::TRANSPARENT:
                        attachment.blendEnable = VK_TRUE;
                        attachment.srcColorBlendFactor = VK_BLEND_FACTOR_SRC_ALPHA;
                        attachment.dstColorBlendFactor = VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA;
                        attachment.colorBlendOp = VK_BLEND_OP_ADD;

                        attachment.srcAlphaBlendFactor = VK_BLEND_FACTOR_ONE;
                        attachment.dstAlphaBlendFactor = VK_BLEND_FACTOR_ZERO;
                        attachment.alphaBlendOp = VK_BLEND_OP_ADD;
                        break;

                case BlendFactor::ADDITIVE:
                        attachment.blendEnable = VK_TRUE;
                        attachment.srcColorBlendFactor = VK_BLEND_FACTOR_ONE;
                        attachment.dstColorBlendFactor = VK_BLEND_FACTOR_ONE;
                        attachment.colorBlendOp = VK_BLEND_OP_ADD;

                        attachment.srcAlphaBlendFactor = VK_BLEND_FACTOR_ZERO;
                        attachment.dstAlphaBlendFactor = VK_BLEND_FACTOR_ONE;
                        attachment.alphaBlendOp = VK_BLEND_OP_ADD;
                        break;
                }

                attachment.colorWriteMask =
                        VK_COLOR_COMPONENT_R_BIT |
                        VK_COLOR_COMPONENT_G_BIT |
                        VK_COLOR_COMPONENT_B_BIT |
                        VK_COLOR_COMPONENT_A_BIT;
        }

        VkPipelineColorBlendStateCreateInfo
                pipelineColorBlendStateCreateInfo{
                        .sType = VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO,
                        .logicOpEnable = VK_FALSE,
                        .logicOp = VK_LOGIC_OP_COPY,
                        .attachmentCount =
                        static_cast<uint32_t>(
                                pipelineColorBlendAttachmentStates.size()
                        ),
                        .pAttachments = pipelineColorBlendAttachmentStates.data(),
                        .blendConstants = {0.f, 0.f, 0.f, 0.f}
                };

        VkPushConstantRange pushConstantRange = {
                .stageFlags = VK_SHADER_STAGE_ALL,
                .offset = 0,
                .size = pipeline.pushConstantSize
        };

        VkPipelineLayoutCreateInfo pipelineLayoutCreateInfo{
                .sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO,
                .setLayoutCount = static_cast<uint32_t>(descriptorSetLayouts.size()),
                .pSetLayouts = descriptorSetLayouts.data(),
                .pushConstantRangeCount = pipeline.pushConstantSize > 0 ? 1u : 0u,
                .pPushConstantRanges = pipeline.pushConstantSize > 0 ? &pushConstantRange : nullptr
        };

        VK_CHECK(
                vkCreatePipelineLayout(
                        pipeline.device,
                        &pipelineLayoutCreateInfo,
                        nullptr,
                        &pipeline.pipelineLayout
                ),
                LSIM::ErrorCode::VK_CREATE_PIPELINE_LAYOUT_FAILURE
        );

        VkGraphicsPipelineCreateInfo graphicsPipelineCreateInfo{
                .sType = VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO,
                .stageCount = static_cast<uint32_t>(shaderStages.size()),
                .pStages = pipelineShaderStageCreateInfos.data(),
                .pVertexInputState = &pipelineVertexInputStateCreateInfo,
                .pInputAssemblyState = &pipelineInputAssemblyStateCreateInfo,
                .pViewportState = &pipelineViewportStateCreateInfo,
                .pRasterizationState = &pipelineRasterizationStateCreateInfo,
                .pMultisampleState = &pipelineMultisampleStateCreateInfo,
                .pDepthStencilState = &pipelineDepthStencilStateCreateInfo,
                .pColorBlendState = &pipelineColorBlendStateCreateInfo,
                .pDynamicState = &pipelineDynamicStateCreateInfo,
                .layout = pipeline.pipelineLayout,
                .renderPass = renderPass,
                .subpass = 0,
                .basePipelineHandle = VK_NULL_HANDLE,
                .basePipelineIndex = -1
        };

        VK_CHECK(
                vkCreateGraphicsPipelines(
                        device,
                        VK_NULL_HANDLE,
                        1,
                        &graphicsPipelineCreateInfo,
                        nullptr,
                        &pipeline.pipeline
                ),
                LSIM::ErrorCode::VK_CREATE_GRAPHICS_PIPELINES_FAILURE
        );

        for (auto shaderModule : shaderModules) {
                vkDestroyShaderModule(device, shaderModule, nullptr);
        }

        return pipeline;
}

void Pipeline::destroy() {
        if (pipeline != VK_NULL_HANDLE) {
                vkDestroyPipeline(device, pipeline, nullptr);
                pipeline = VK_NULL_HANDLE;
        }

        if (pipelineLayout != VK_NULL_HANDLE) {
                vkDestroyPipelineLayout(device, pipelineLayout, nullptr);
                pipelineLayout = VK_NULL_HANDLE;
        }

        device = VK_NULL_HANDLE;
}

Pipeline::~Pipeline() {
        destroy();
}
