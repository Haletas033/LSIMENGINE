#include <unordered_set>
#include <rendering/material.traits.h>

#include "glm/gtc/type_ptr.hpp"
#include "utils/fileIO.h"

void ComponentTraits<Material>::texturePopup(
        Material& material,
        const std::string& path,
        const std::string& texName,
        const std::string& useName
) {
        if (ImGui::BeginPopupModal(
                "Texture Settings",
                nullptr,
                ImGuiWindowFlags_AlwaysAutoResize
        )) {
                static int filterIndex = 1;
                static int typeIndex = 0;

                const char* filters[] = {
                        "Nearest",
                        "Linear"
                };

                const char* types[] = {
                        "Color",
                        "Data",
                };

                ImGui::Text("Texture Configuration");

                ImGui::Separator();

                ImGui::Text("Filter Mode");
                ImGui::Combo(
                        "##Filter",
                        &filterIndex,
                        filters,
                        IM_ARRAYSIZE(filters)
                );

                ImGui::Text("Texture Type");
                ImGui::Combo(
                        "##Type",
                        &typeIndex,
                        types,
                        IM_ARRAYSIZE(types)
                );


                if (ImGui::Button("Finish")) {
                        const auto tex = ResourceManager::addTexture(
                                path,
                                path,
                                filterIndex == 0
                                        ? VK_FILTER_NEAREST
                                        : VK_FILTER_LINEAR,
                                static_cast<TextureType>(typeIndex)
                        );

                        if (tex) {
                                material.setProperty(
                                        texName,
                                        tex.value()->bindlessIndex
                                );

                                material.setProperty(useName, 1);
                        }

                        ImGui::CloseCurrentPopup();
                }

                ImGui::SameLine();

                if (ImGui::Button("Cancel")) {
                        ImGui::CloseCurrentPopup();
                }


                ImGui::EndPopup();
        }
}

std::expected<void, LSIM::Error> ComponentTraits<Material>::inspect(
        Registry& registry,
        SharedState& sharedState,
        const EntityHandle self
) {
        if (ImGui::CollapsingHeader("Material")) {
                auto material = registry.getComponent<Material>(self);
                auto pipeline = ResourceManager::getPipeline(material->getPipeline());

                ImGui::SeparatorText("Properties:");

                std::unordered_set<std::string> skipNames{};
                for (const auto& name : pipeline->getPushConstantPropertyOrder()) {
                        if (skipNames.contains(name)) continue;

                        const auto& property = material->getProperties().at(name);
                        const auto pcProperty = pipeline->getPushConstantProperties().at(name);
                        if (hasFlags(pcProperty.flags, PropertyFlags::HIDDEN)) continue;

                        ImGui::PushID(name.c_str());

                        std::string otherName;

                        if (name.starts_with("use")) {
                                otherName = name.substr(3);

                                if (!otherName.empty())
                                        otherName[0] = static_cast<char>(std::tolower(otherName[0]));

                                otherName += "Tex";
                        }
                        else if (name.ends_with("Tex")) {
                                otherName = "use" + name.substr(0, name.size() - 3);

                                if (otherName.size() > 3)
                                        otherName[3] = static_cast<char>(std::toupper(otherName[3]));
                        }

                        static std::string selectedPath;
                        static std::string selectedTexName;
                        static std::string selectedUseName;

                        if (!otherName.empty() && material->getProperties().contains(otherName)) {
                                auto texName = name.ends_with("Tex") ? name : otherName;
                                auto useName = name.starts_with("use") ? name : otherName;
                                if (ImGui::Button(texName.c_str())) {
                                        auto path = IO::OpenDialog("Image Files\0*.png;*.jpg;*.jpeg;*.bmp;*.tga\0All Files\0*.*\0");
                                        if (!path.empty()) {
                                                selectedPath = path;
                                                selectedTexName = texName;
                                                selectedUseName = useName;

                                                ImGui::OpenPopup("Texture Settings");
                                        }
                                }

                                if (!selectedPath.empty()) {
                                        texturePopup(
                                            *material,
                                            selectedPath,
                                            selectedTexName,
                                            selectedUseName
                                        );
                                }

                                ImGui::SameLine();

                                if (ImGui::Button("Remove")) {
                                        material->setProperty(texName, 0);
                                        material->setProperty(useName, 0);
                                }

                                ImGui::PopID();
                                skipNames.insert(otherName);
                                continue;
                        }

                        float min = pcProperty.min == 0.f ? 0.f : pcProperty.min;
                        float max = pcProperty.max == 0.f ? 10.f : pcProperty.max;

                        std::visit([=]<typename T0>(T0 &&arg) {
                                using T = std::remove_cvref_t<T0>;
                                if constexpr (std::is_same_v<int, T>) {
                                        if (pcProperty.inputType == PropertyInputType::SLIDER) {
                                                addPropertyField(arg, material, name, [=](const char* l, T* v) {
                                                        return ImGui::SliderInt(l, v, min, max);
                                                });
                                        } else {
                                                addPropertyField(arg, material, name, [](const char* l, T* v) {
                                                        return ImGui::InputInt(l, v);
                                                });
                                        }
                                } else if constexpr (std::is_same_v<float, T>) {
                                        if (pcProperty.inputType == PropertyInputType::SLIDER) {
                                                addPropertyField(arg, material, name, [=](const char* l, T* v) {
                                                        return ImGui::SliderFloat(l, v, min, max);
                                                });
                                        } else {
                                                addPropertyField(arg, material, name, [](const char* l, T* v) {
                                                        return ImGui::InputFloat(l, v);
                                                });
                                        }
                                } else if constexpr (std::is_same_v<glm::vec3, T>) {
                                        if (pcProperty.inputType == PropertyInputType::COLOR) {
                                                addPropertyField(arg, material, name, [](const char* l, T* v) {
                                                        return ImGui::ColorEdit3(l, glm::value_ptr(*v));
                                                });
                                        }
                                        else {
                                                addPropertyField(arg, material, name, [](const char* l, T* v) {
                                                        return ImGui::InputFloat3(l, glm::value_ptr(*v));
                                                });
                                        }
                                } else if constexpr (std::is_same_v<glm::vec4, T>) {
                                        if (pcProperty.inputType == PropertyInputType::COLOR) {
                                                addPropertyField(arg, material, name, [](const char* l, T* v) {
                                                        return ImGui::ColorEdit4(l, glm::value_ptr(*v));
                                                });
                                        }
                                        else {
                                                addPropertyField(arg, material, name, [](const char* l, T* v) {
                                                        return ImGui::InputFloat4(l, glm::value_ptr(*v));
                                                });
                                        }
                                } else if constexpr (std::is_same_v<glm::mat3, T>) {
                                        glm::vec3 c0 = arg[0];
                                        glm::vec3 c1 = arg[1];
                                        glm::vec3 c2 = arg[2];

                                        ImGui::TextUnformatted(name.c_str());
                                        ImGui::PushID(name.c_str());

                                        bool changed = false;
                                        changed |= ImGui::InputFloat3("##X", glm::value_ptr(c0));
                                        changed |= ImGui::InputFloat3("##Y", glm::value_ptr(c1));
                                        changed |= ImGui::InputFloat3("##Z", glm::value_ptr(c2));

                                        ImGui::PopID();

                                        if (changed) {
                                            material->setProperty(name, glm::mat3(c0, c1, c2));
                                        }
                                } else if constexpr (std::is_same_v<glm::mat4, T>) {
                                        glm::vec4 c0 = arg[0];
                                        glm::vec4 c1 = arg[1];
                                        glm::vec4 c2 = arg[2];
                                        glm::vec4 c3 = arg[3];

                                        ImGui::TextUnformatted(name.c_str());
                                        ImGui::PushID(name.c_str());

                                        bool changed = false;
                                        changed |= ImGui::InputFloat4("##X", glm::value_ptr(c0));
                                        changed |= ImGui::InputFloat4("##Y", glm::value_ptr(c1));
                                        changed |= ImGui::InputFloat4("##Z", glm::value_ptr(c2));
                                        changed |= ImGui::InputFloat4("##W", glm::value_ptr(c3));

                                        ImGui::PopID();

                                        if (changed) {
                                            material->setProperty(name, glm::mat4(c0, c1, c2, c3));
                                        }
                                }
                        }, property);

                        ImGui::PopID();
                }
        }

        return {};
}

std::vector<uint8_t> ComponentTraits<Material>::serialize(Registry& registry, const EntityHandle self) {
        const auto material = registry.getComponent<Material>(self);
        std::vector<uint8_t> data{};

        const auto append = [&data](const void* ptr, const size_t size) {
                const auto* bytes = static_cast<const uint8_t*>(ptr);
                data.insert(data.end(), bytes, bytes + size);
        };

        // Property count
        const auto propertyCount =
                static_cast<std::uint32_t>(material->getProperties().size());
        append(&propertyCount, sizeof(propertyCount));

        for (const auto& [name, value] : material->getProperties()) {
                // Serialize name
                const auto nameSize = static_cast<std::uint32_t>(name.size());
                append(&nameSize, sizeof(nameSize));
                append(name.data(), name.size());

                // Serialize variant index
                const auto type = static_cast<PropertyType>(value.index());
                append(&type, sizeof(type));

                std::visit([&append](const auto& v) {
                    append(&v, sizeof(v));
                }, value);
        }

        const std::string shader = material->getPipeline();
        const auto shaderSize = static_cast<std::uint32_t>(shader.size());
        append(&shaderSize, sizeof(shaderSize));
        append(shader.data(), shader.size());

        return data;
}

std::expected<std::any, LSIM::Error> ComponentTraits<Material>::deserialize(
        const Device& device, Command& command, const std::vector<uint8_t>& data, size_t& ptr) {
        Material result{};

        const auto read = [&data, &ptr](void* dst, const size_t size) {
                if (ptr + size > data.size()) {
                        throw std::runtime_error("Invalid Material data");
                }

                std::memcpy(dst, data.data() + ptr, size);
                ptr += size;
        };

        const auto readString = [&read]() -> std::string {
                std::uint32_t size;
                read(&size, sizeof(size));

                std::string str(size, '\0');

                if (size > 0) {
                        read(str.data(), size);
                }

                return str;
        };

        // Properties
        std::uint32_t propertyCount;
        read(&propertyCount, sizeof(propertyCount));

        for (std::uint32_t i = 0; i < propertyCount; ++i) {
                const std::string name = readString();

                PropertyType type;
                read(&type, sizeof(type));

                switch (type) {
                        case PropertyType::INT:
                                int intValue;
                                read(&intValue, sizeof(intValue));
                                result.setProperty(name, intValue);
                                break;
                        case PropertyType::FLOAT:
                                float floatValue;
                                read(&floatValue, sizeof(floatValue));
                                result.setProperty(name, floatValue);
                                break;
                        case PropertyType::VEC3:
                                glm::vec3 vec3;
                                read(&vec3, sizeof(vec3));
                                result.setProperty(name, vec3);
                                break;
                        case PropertyType::VEC4:
                                glm::vec4 vec4;
                                read(&vec4, sizeof(vec4));
                                result.setProperty(name, vec4);
                                break;
                        case PropertyType::MAT3:
                                glm::mat3 mat3;
                                read(&mat3, sizeof(mat3));
                                result.setProperty(name, mat3);
                                break;
                        case PropertyType::MAT4:
                                glm::mat4 mat4;
                                read(&mat4, sizeof(mat4));
                                result.setProperty(name, mat4);
                                break;
                }
        }

        // Shader
        const std::string shader = readString();

        result.addPipeline(shader);

        return result;
}
