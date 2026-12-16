#ifndef CAMERA_CLASS_H
#define CAMERA_CLASS_H

#define GLM_ENABLE_EXPERIMENTAL
#define GLFW_INCLUDE_NONE
#include <expected>
#include<GLFW/glfw3.h>
#include<glm/glm.hpp>
#include<glm/gtc/matrix_transform.hpp>
#include<glm/gtc/type_ptr.hpp>
#include<glm/gtx/vector_angle.hpp>

#include "LSIMtypes.h"
#include "vk/buffer.h"
#include "vk/descriptorSet.h"
#include "vk/device.h"

struct CameraUBO {
        glm::mat4 view{1.0f};
        glm::mat4 proj{1.0f};
        glm::mat4 invView = glm::inverse(view);
        glm::mat4 invProj = glm::inverse(proj);
        glm::vec3 cameraPos{0.f, 0.f, 0.f};
        float _padding{};
};

class Camera {
private:
        glm::vec3 position{};
        glm::vec3 orientation = glm::vec3(0.0f, 0.0f, -1.0f);
        glm::vec3 up = glm::vec3(0.0f, 1.0f, 0.0f);

        bool firstMouseMove = true;

        int width{};
        int height{};

        double lastMouseX = 0.0;
        double lastMouseY = 0.0;

        float FOV = 90.f;
        float near = 0.1f;
        float far = 1000.f;

        CameraUBO UBO;

        std::array<Buffer, 2> perFrameUBOs{};
        DescriptorSet descriptorSet{};

public:
        struct CameraDirection {
                glm::vec3 forward, side;
        };

        Camera() = default;

        static void scroll_callback(GLFWwindow* window, double xOffset, double yOffset);

        static std::expected<Camera, LSIM::Error> create(const Device&, int width, int height, glm::vec3 position);
        std::expected<void, LSIM::Error> update(uint32_t frameIndex);
        [[nodiscard]] const DescriptorSet& getDescriptorSet() const { return descriptorSet; }

        void Inputs(GLFWwindow* window, float deltaTime);

        [[nodiscard]] glm::vec3 getPosition() const { return position; }
        [[nodiscard]] CameraUBO getCameraUBO() const { return UBO; }

        [[nodiscard]] CameraDirection getDirection() const;

        friend class Context;
};

#endif
