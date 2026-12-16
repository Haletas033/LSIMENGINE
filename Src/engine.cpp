#include "engine.h"

#include "ECS/name.h"
#include "ECS/nameSystem.h"
#include "ECS/systemManager.h"
#include "editor/editorGUI.h"
#include "geometry/transformSystem.h"
#include "gl/gl.h"
#include "platform/window.h"
#include "rendering/light.h"
#include "rendering/renderSystem.h"
#include "scene/script.h"
#include "utils/fileIO.h"
#include "utils/json.h"
#include "utils/meshPicking.h"
#include "utils/texture.h"

static Defaults s_defaults;
static std::string s_working;
static nlohmann::ordered_json s_config;

Engine::Engine(const int argc, char** argv) {
	if (argc >= 2) {
		for (int i = 1; i < argc; ++i) {
			workingDir += argv[i];
			if (i != argc - 1)
				workingDir += ' ';
		}
		workingDir += '/';
	}
}

std::expected<void, LSIM::Error> Engine::initializeConfig() {
	//Load config
	engineDefaults = JSONManager::InitJSON(workingDir + "config/config.json", config);

	s_defaults = engineDefaults;
	s_working = workingDir;
	s_config = config;

	Logger::InitEngineLogger();
 
	return {};
}

std::expected<void, LSIM::Error> Engine::loadShaders() {
	std::vector<ShaderStage> PBRShaderStages = {
		{"shaders/gbuffer.vert.spv", VK_SHADER_STAGE_VERTEX_BIT},
		{"shaders/gbuffer.frag.spv", VK_SHADER_STAGE_FRAGMENT_BIT}
	};
	auto PBRSdr = Pipeline::create(
		context.device.getLogicalDevice(),
		context.swapchain.getExtent(),
		context.gbufferRenderPass.get(),
		PBRShaderStages,
		{camera.getDescriptorSet().getLayout(), ResourceManager::getBindlessLayout()},
		PipelineConfig{}
	);
	if (!PBRSdr) return std::unexpected(PBRSdr.error());

	ResourceManager::addPipeline("PBRShader", std::move(*PBRSdr));

	// auto skySdr = Pipeline::create({skyboxVert, skyboxFrag});
	// if (!skySdr) return std::unexpected(skySdr.error());
	//
	// ResourceManager::addPipeline("skyboxShader", std::move(skySdr));

	return {};
}

std::expected<void, LSIM::Error> Engine::loadResources() {
	Gui::Initialize(window, context);

	Mesh::command = &context.command;
	Mesh::device = &context.device;

	return loadShaders();
}

std::expected<void, LSIM::Error> Engine::initializeSystems() {
	SystemManager::getDefaultSystemManager().addAtStage<NameSystem>(SystemStage::PRE_UPDATE);
	SystemManager::getDefaultSystemManager().addAtStage<TransformSystem>(SystemStage::PRE_PHYSICS);

	SystemManager::getDefaultSystemManager().addAtStage<RenderSystem>(
		std::make_unique<RenderSystem>(MeshPool::getDefaultMeshPool(), camera, scene, aspect),
		SystemStage::RENDER
	);

	return {};
}

std::optional<LSIM::Error> Engine::initializeScripts() {
	Script::InstantiateAll();
	for (const auto script : Script::GetAllScripts()) script->Start();

	engineLogger("stdInfo", "Successfully started all scripts");

	return std::nullopt;
}

void Engine::updateAspect() {
	glfwGetFramebufferSize(window, &windowWidth, &windowHeight);

	if (windowHeight > 0) {
		aspect = static_cast<float>(windowWidth)
			/ static_cast<float>(windowHeight);
	}
}

void Engine::updateTime() {
	const auto currentTime = static_cast<float>(glfwGetTime());
	deltaTime = currentTime - lastTime;
	lastTime = currentTime;
}

std::expected<void, LSIM::Error> Engine::updateSystems() {
	SystemManager::getDefaultSystemManager().update(context, SystemStage::PRE_UPDATE, Registry::getDefaultRegistry(), deltaTime);

	SystemManager::getDefaultSystemManager().update(context, SystemStage::PRE_PHYSICS, Registry::getDefaultRegistry(), deltaTime);
	SystemManager::getDefaultSystemManager().update(context, SystemStage::PHYSICS, Registry::getDefaultRegistry(), deltaTime);
	SystemManager::getDefaultSystemManager().update(context, SystemStage::POST_PHYSICS, Registry::getDefaultRegistry(), deltaTime);

	if (windowWidth > 0 && windowHeight > 0) {
		SystemManager::getDefaultSystemManager().update(context, SystemStage::PRE_RENDER, Registry::getDefaultRegistry(), deltaTime);
		SystemManager::getDefaultSystemManager().update(context, SystemStage::RENDER, Registry::getDefaultRegistry(), deltaTime);
		SystemManager::getDefaultSystemManager().update(context, SystemStage::POST_RENDER, Registry::getDefaultRegistry(), deltaTime);
	}

	SystemManager::getDefaultSystemManager().update(context, SystemStage::POST_UPDATE, Registry::getDefaultRegistry(), deltaTime);

	return {};
}

std::expected<void, LSIM::Error> Engine::start() {
	LSIM_CHECK(initializeConfig());
	LSIM_CHECK(Window::initializeWindow(window));

	auto ctx = Context::createBase(window);
	if (!ctx) return std::unexpected(ctx.error());
	context = std::move(*ctx);

	const Defaults defaults = EngineContext::getDefaults();
	auto cameraRes = Camera::create(
		context.device,
		static_cast<int>(defaults.defaultWindowWidth),
		static_cast<int>(defaults.defaultWindowHeight),
		glm::vec3(0.0f, 0.0f, 2.0f)
	);
	if (!cameraRes) return std::unexpected(cameraRes.error());
	camera = std::move(*cameraRes);

	LSIM_CHECK(context.initializeRenderer(window, camera));

	LSIM_CHECK(loadResources());
	LSIM_CHECK(Inputs::initializeInput(context.device, context.command, inputs, window, editorInputs, scene, sharedState, camera));
	LSIM_CHECK(Scene::initializeScene(context.device, context.command, sharedState, camera, skybox));
	EditorGUI::init(sharedState, skybox, scene, mouseX, mouseY);
	LSIM_CHECK(initializeSystems());

	#ifdef GAME
	LSIM_CHECK(initializeScripts());
	#endif
	return {};
}

std::expected<void, LSIM::Error> Engine::update() {
	engineLogger("stdInfo", "Starting main gameplay loop");
	while (!glfwWindowShouldClose(window)) {
		updateAspect();
		updateTime();

		glfwPollEvents();

		LSIM_CHECK(Inputs::handleInputs(inputs, window, scene, camera, deltaTime));

		#ifndef GAME
		LSIM_CHECK(MeshPicking::handleMeshPicking(window, mouseX, mouseY, windowWidth, windowHeight, camera, sharedState));
		#endif

		LSIM_CHECK(updateSystems());

		#ifdef GAME
		for (auto script : Script::GetAllScripts()) script->Update(deltaTime);
		#endif

		glfwSwapBuffers(window);
	}

	return {};
}

Engine::~Engine() {
	engineLogger("stdInfo", "Exiting L-SIMENGINE");
	vkDeviceWaitIdle(context.device.getLogicalDevice());

	Gui::DeleteNodeRecursively(Gui::root);
	Gui::CleanUp(context);

	Registry::getDefaultRegistry() = Registry{};
	MeshPool::getDefaultMeshPool() = MeshPool{};
	ResourceManager::clear();

	SystemManager::getDefaultSystemManager().clear();

	camera = {};
	glfwDestroyWindow(window);
	glfwTerminate();

	engineLogger("stdInfo", "Successfully exited L-SIMENGINE");
}

Defaults& EngineContext::getDefaults() {
	return s_defaults;
}

const nlohmann::ordered_json& EngineContext::getConfig() {
	return s_config;
}

const std::string& EngineContext::getWorkingDir() {
	return s_working;
}