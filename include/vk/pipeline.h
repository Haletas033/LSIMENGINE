#ifndef LSIM_PIPELINE_H
#define LSIM_PIPELINE_H
#include <expected>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>
#include <vulkan/vulkan_core.h>

#include "geometry/meshData.h"
#include "LSIMtypes.h"

enum class PropertyType {
        INT,
        FLOAT,
        VEC3,
        VEC4,
        MAT3,
        MAT4
};

enum class PropertyFlags : uint8_t {
        NONE = 0,
        HIDDEN = 1 << 0,
        INTERNAL = 1 << 1,
        PADDING = 1 << 2,
        READONLY = 1 << 3
};

enum class PropertyInputType {
        DEFAULT,
        SLIDER,
        COLOR,
        CHECK
};

constexpr PropertyFlags operator|(const PropertyFlags a, const PropertyFlags b) {
        return static_cast<PropertyFlags>(std::to_underlying(a) | std::to_underlying(b));
}

constexpr PropertyFlags& operator|=(PropertyFlags& a, const PropertyFlags b) {
        return a = a | b;
}

constexpr PropertyFlags operator&(const PropertyFlags a, const PropertyFlags b) {
        return static_cast<PropertyFlags>(std::to_underlying(a) & std::to_underlying(b));
}

constexpr PropertyFlags& operator&=(PropertyFlags& a, const PropertyFlags b) {
        return a = a & b;
}

constexpr PropertyFlags operator~(const PropertyFlags flags) {
        return static_cast<PropertyFlags>(~std::to_underlying(flags));
}

constexpr bool hasFlags(const PropertyFlags flags, const PropertyFlags flag) {
        return (flags & flag) == flag;
}

struct PushConstantProperty {
        size_t offset;
        PropertyType type;
        PropertyFlags flags;
        PropertyInputType inputType;
        float min;
        float max;
};

enum class BlendFactor {
        OPAQUE,
        TRANSPARENT,
        ADDITIVE
};

struct PipelineConfig {
        VkPrimitiveTopology primitiveTopology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST;
        VkCullModeFlags cullModeFlags = VK_CULL_MODE_BACK_BIT;
        VkFrontFace frontFace = VK_FRONT_FACE_COUNTER_CLOCKWISE;
        VkPolygonMode polygonMode = VK_POLYGON_MODE_FILL;
        VkSampleCountFlagBits sampleCountFlagBits = VK_SAMPLE_COUNT_1_BIT;
        VkCompareOp depthCompareOp = VK_COMPARE_OP_LESS;
        BlendFactor blendFactor = BlendFactor::OPAQUE;
        uint32_t colorAttachmentCount = 3;
        bool blendingEnabled = true;
        bool depthTest = true;
        bool depthWrite = true;
        bool fullscreen = false;
};

struct ShaderStage {
        std::string path{};
        VkShaderStageFlagBits stage{};
};

class Pipeline {
private:
        VkDevice device{VK_NULL_HANDLE};
        VkPipeline pipeline{VK_NULL_HANDLE};
        VkPipelineLayout pipelineLayout{VK_NULL_HANDLE};

        std::vector<std::string> pushConstantPropertyOrder{};
        std::unordered_map<std::string, PushConstantProperty> pushConstantProperties{};
        uint32_t pushConstantSize = 0;

public:
        Pipeline() = default;

        Pipeline(const Pipeline&) = delete;
        Pipeline& operator=(const Pipeline&) = delete;

        Pipeline(Pipeline&& other) noexcept;
        Pipeline& operator=(Pipeline&& other) noexcept;

        static std::expected<Pipeline, LSIM::Error> create(
                VkDevice device,
                VkExtent2D extent,
                VkRenderPass renderPass,
                const std::vector<ShaderStage> &shaderStages,
                const std::vector<VkDescriptorSetLayout> &descriptorSetLayouts, PipelineConfig config
        );

        [[nodiscard]] VkPipeline getPipeline() const { return pipeline; }
        [[nodiscard]] VkPipelineLayout getPipelineLayout() const { return pipelineLayout; }
        [[nodiscard]] std::unordered_map<std::string, PushConstantProperty> getPushConstantProperties() const {
                return pushConstantProperties;
        }
        [[nodiscard]] std::vector<std::string> getPushConstantPropertyOrder() const { return pushConstantPropertyOrder; }
        [[nodiscard]] uint32_t getPushConstantSize() const { return pushConstantSize; }

        void destroy();

        ~Pipeline();
};

#endif //LSIM_PIPELINE_H
