#include "App.hpp"
#include "game/CarBuilder.hpp"
#include "scene/Lights.hpp"
#include "scene/CameraController.hpp"
#include "scene/WheelAnimator.hpp"
#include "InputHandler.hpp"
#include "scene/TerrainStreamer.hpp"
#include "game/CarSpec.hpp"
#include "scene/Sky.hpp"
#include <cmath>
#include <iostream>

using namespace threepp;

App::App()
    : canvas_("Bilsimulator", {{"aa", 4}}),
      renderer_(canvas_.size()),
      scene_(Scene::create()),
      camera_(PerspectiveCamera::create(60, canvas_.aspect(), 0.1, 1500)) {

    std::cout << "[App] Initializing Bilsimulator...\n";

    // Enable shadow mapping for realistic lighting
    renderer_.shadowMap().enabled = true;
    std::cout << "[App] Renderer initialized with shadows\n";

    // Setup scene, physics, and environment
    setupScene();
    std::cout << "[App] Scene configured\n";

    // Setup input handling
    inputHandler_ = std::make_shared<InputHandler>();
    canvas_.addKeyListener(*inputHandler_);

    // Bind input callbacks to car controls
    inputHandler_->onForward = [this](bool pressed) {
        input_.forward = pressed;
    };
    inputHandler_->onBackward = [this](bool pressed) {
        input_.backward = pressed;
    };
    inputHandler_->onLeft = [this](bool pressed) {
        input_.left = pressed;
    };
    inputHandler_->onRight = [this](bool pressed) {
        input_.right = pressed;
    };
    inputHandler_->onReset = [this]() {
        if (physics_) physics_->resetCar();
    };
    inputHandler_->onCycleCamera = [this]() {
        if (cameraController_) cameraController_->cycleMode();
    };

    // Handle window resize
    canvas_.onWindowResize([this](WindowSize size) {
        camera_->aspect = size.aspect();
        camera_->updateProjectionMatrix();
        renderer_.setSize(size);
    });

    // Load default car and begin
    loadDefaultCar();
    std::cout << "[App] Default car loaded. Ready to drive!\n";
}

App::~App() = default;

void App::setupScene() {
    // Set sky blue background
    const Color skyColor = Color::skyblue;
    scene_->background = skyColor;
    renderer_.setClearColor(skyColor);

    // Configure environment parameters
    envCfg_.roadWidth = 14.f;
    envCfg_.curveAmp = 6.f;
    envCfg_.curveFreq = 0.015f;
    envCfg_.roadSegment = 8.f;

    // Enable buildings
    envCfg_.addBuildings = true;
    envCfg_.minBuildingsPerCell = 1;
    envCfg_.maxBuildingsPerCell = 4;
    envCfg_.addTrees = true;
    envCfg_.treeCount = 300;

    streamer_ = std::make_unique<TerrainStreamer>(*scene_, envCfg_);
    physics_ = std::make_unique<PhysicsWorld>(scene_, envCfg_);

    auto lights = createLights();
    scene_->add(lights);

    if (!sky_) sky_ = std::make_unique<Sky>(scene_);
#ifndef PROJECT_SOURCE_DIR
#define PROJECT_SOURCE_DIR ""
#endif
    const std::string skyPath = std::string(PROJECT_SOURCE_DIR) + "/assets/sky/skyc.png";
    std::cout << "[App] Initializing sky: " << skyPath << std::endl;
    sky_->init(skyPath);
}

void App::loadDefaultCar() {
    CarSpec spec; // defaults point to aventador assets
    createCarFromSpec(spec);

    if (physics_) {
        physics_->setCarMesh(carMesh_);
        physics_->resetCar();
    }

    // Third-person camera
    camera_->position.set(0, 4.5f, 9.0f);
    camera_->lookAt(carMesh_ ? carMesh_->position : Vector3(0,0,0));
    cameraController_ = std::make_unique<CameraController>(camera_, carMesh_ ? carMesh_ : std::shared_ptr<Object3D>(), 9.0f, 4.5f, 3.f);
    // Start in back view
    if (cameraController_) cameraController_->setMode(CameraController::CameraMode::ThirdPersonBack);
}

void App::createCarFromSpec(const CarSpec& spec) {
    // Remove previous mesh if any
    if (carMesh_ && carMesh_->parent) carMesh_->parent->remove(*carMesh_);

    std::cout << "[App] Building car: " << spec.name << std::endl;
    const game::BuiltCar built = game::buildCar(spec);
    carMesh_ = built.root;
    if (carMesh_) {
        scene_->add(carMesh_);
        Box3 bx; bx.setFromObject(*carMesh_); Vector3 size; bx.getSize(size);
        std::cout << "[App] Car mesh added. Bounds size: (" << size.x << ", " << size.y << ", " << size.z << ")" << std::endl;
    } else {
        std::cout << "[App] Car mesh is null (fallback?)" << std::endl;
    }

    // Setup wheel animation
    if (!wheelAnimator_) wheelAnimator_ = std::make_unique<WheelAnimator>();
    wheelAnimator_->setWheels(built.wheels);
    std::cout << "[App] Wheels: " << wheelAnimator_->wheelCount() << std::endl;
}

void App::run() {
    Clock clock;
    std::cout << "[App] Entering main loop" << std::endl;
    canvas_.animate([&] {
        try {
            float dt = clock.getDelta();

            // Physics
            if (physics_) {
                if ((++indexFrameCounter_ % 10) == 0) physics_->updateIndex();
                physics_->applyInput(input_, dt);
                physics_->step(dt);
            }

            // Camera and streaming
            if (cameraController_) cameraController_->update(dt);
            if (streamer_ && carMesh_) streamer_->update(carMesh_->position);

            // Animate wheels
            if (wheelAnimator_ && carMesh_) {
                wheelAnimator_->update(carMesh_->position, carMesh_->rotation.y, input_, dt);
            }

             if (sky_) sky_->update(camera_);
             renderer_.render(*scene_, *camera_);
         } catch (const std::exception& e) {
             std::cerr << "[App] Exception in frame: " << e.what() << std::endl;
             throw; // let main() catch it and exit
         } catch (...) {
             std::cerr << "[App] Unknown exception in frame" << std::endl;
             throw;
         }
     });
 }
