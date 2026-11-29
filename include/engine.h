#ifndef LSIM_ENGINE_H
#define LSIM_ENGINE_H
#include "editor/editorInputs.h"
#include "editor/sharedState.h"
#include "nlohmann/json.hpp"
#include "scene/camera.h"
#include "scene/scene.h"
#include "utils/defaults.h"
#include "vk/context.h"

class Engine {
private:
        double mouseX{}, mouseY{};
        int windowWidth{}, windowHeight{};
        float aspect{};
        float deltaTime{};
        float lastTime{};
        Defaults engineDefaults{};
        nlohmann::ordered_json config{};
        Scene scene {};
        Camera camera {};
        GLFWwindow* window = nullptr;
        std::string workingDir;
        SharedState sharedState{};
        Context context{};
        Inputs inputs{};
        EditorInputs editorInputs{};
        EntityHandle skybox = EntityHandle::invalid();

        [[nodiscard]] std::expected<void, LSIM::Error> initializeConfig();
        [[nodiscard]] std::expected<void, LSIM::Error> loadShaders();
        [[nodiscard]] std::expected<void, LSIM::Error> loadResources();
        [[nodiscard]] std::expected<void, LSIM::Error> initializeSystems();
        [[nodiscard]] std::optional<LSIM::Error> initializeScripts();
        [[nodiscard]] std::expected<void, LSIM::Error> updateSystems();

        void updateAspect();

        void updateTime();

public:
        Engine(int argc, char **argv);

        [[nodiscard]] std::expected<void, LSIM::Error> start();
        [[nodiscard]] std::expected<void, LSIM::Error> update();

        ~Engine();
};

#endif //LSIM_ENGINE_H
