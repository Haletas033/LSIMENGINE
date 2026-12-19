#include <rendering/material.h>

#include "utils/logging/log.h"

void Material::loadProperties() {
        for (const auto& [propertyName, info] :
        ResourceManager::getPipeline(pipeline)->getPushConstantProperties()
) {
                switch (info.type) {
                case PropertyType::INT:
                        properties[propertyName] = int{};
                        break;

                case PropertyType::FLOAT:
                        properties[propertyName] = float{};
                        break;

                case PropertyType::VEC3:
                        properties[propertyName] = glm::vec3(0.0f);
                        break;

                case PropertyType::VEC4:
                        properties[propertyName] = glm::vec4(0.0f);
                        break;

                case PropertyType::MAT3:
                        properties[propertyName] = glm::mat3(1.0f);
                        break;

                case PropertyType::MAT4:
                        properties[propertyName] = glm::mat4(1.0f);
                        break;
                }
}
}

void Material::addPipeline(const std::string& name) {
        if (!pipeline.empty()) {
                engineLogger("stdError", "Material already has pipeline");
                return;
        }

        const auto& pipelines = ResourceManager::getPipelines();
        if (const auto it = pipelines.find(name); it != pipelines.end()) {
                pipeline = it->first;
        }
        else {
                engineLogger("stdError", "No pipeline named: \"" + name + "\" exists.");
                return;
        }

        loadProperties();
}

void Material::setPipeline(const std::string& name, Pipeline&& pipelineToUse) {
        const auto& pipelines = ResourceManager::getPipelines();

        if (!pipelines.contains(name)) {
                ResourceManager::addPipeline(name, std::move(pipelineToUse));
        }

        pipeline = name;

        loadProperties();
}

void Material::addPipeline(const std::string& name, Pipeline&& pipelineTouse) {
        if (!pipeline.empty()) {
                engineLogger("stdError", "Material already has a pipeline.");
                return;
        }

        setPipeline(name, std::move(pipelineTouse));
}

Material Material::createStandardPBR() {
        Material mat;
        mat.addPipeline("PBRShader");

        std::expected<void, LSIM::Error> res{};
        res = mat.setProperty("roughness", 0.5f);
        if (!res) throw std::runtime_error("PBRShader missing roughness");
        res = mat.setProperty("albedoColor", glm::vec4(1.f));
        if (!res) throw std::runtime_error("PBRShader missing albedoColor");
        return mat;
}
