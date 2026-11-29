#ifndef LSIM_EDITORGUI_H
#define LSIM_EDITORGUI_H
#include <optional>

#include "LSIMtypes.h"
#include "sharedState.h"
#include "vk/context.h"

class Engine;

class EditorGUI {
private:
        friend class Engine;
        friend class RenderSystem;

        static SharedState* s_sharedState;
        static EntityHandle* s_skybox;
        static Scene* s_scene;
        static double* s_mouseX;
        static double* s_mouseY;

        static void init(SharedState& sharedState, EntityHandle& skybox, Scene& scene, double& mouseX, double& mouseY) {
                s_sharedState = &sharedState;
                s_skybox = &skybox;
                s_scene = &scene;
                s_mouseX = &mouseX;
                s_mouseY = &mouseY;
        }

        static std::expected<void, LSIM::Error> updateGUI(Context& context);
};

#endif //LSIM_EDITORGUI_H
