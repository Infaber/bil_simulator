#include "App.hpp"
#include "game/CarBuilder.hpp"
#include "game/PowerupManager.hpp"
#include "game/Powerup.hpp"
#include "game/LineFollowerMode.hpp"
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

    // Enable shadow mapping for realistic lighting
    renderer_.shadowMap().enabled = true;

    // Setup scene, physics, and environment
    setupScene();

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
    inputHandler_->onDrift = [this](bool pressed) {
        input_.drift = pressed;
    };
    inputHandler_->onReset = [this]() {
        if (physics_) physics_->resetCar();
    };
    inputHandler_->onCycleCamera = [this]() {
        if (cameraController_) cameraController_->cycleMode();
    };
    inputHandler_->onUsePowerup = [this]() {
        if (powerupManager_) powerupManager_->activateHeldPowerup();
    };
    inputHandler_->onToggleLineFollower = [this]() {
        if (lineFollower_) {
            lineFollower_->setEnabled(!lineFollower_->isEnabled());
        }
    };

    // Handle window resize
    canvas_.onWindowResize([this](WindowSize size) {
        camera_->aspect = size.aspect();
        camera_->updateProjectionMatrix();
        renderer_.setSize(size);
    });

    // Load default car and begin
    loadDefaultCar();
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

    // Trees: target average prefab height (tweak as needed)
    envCfg_.treeTargetHeight = 12.f;

    // Enable buildings
    envCfg_.addBuildings = true;
    envCfg_.minBuildingsPerCell = 1;
    envCfg_.maxBuildingsPerCell = 4;
    envCfg_.addTrees = true;
    envCfg_.treeCount = 300;

    streamer_ = std::make_unique<TerrainStreamer>(*scene_, envCfg_);
    physics_ = std::make_unique<PhysicsWorld>(scene_, envCfg_);
    powerupManager_ = std::make_unique<PowerupManager>(*scene_);
    lineFollower_ = std::make_unique<LineFollowerMode>(camera_, renderer_);

    auto lights = createLights();
    scene_->add(lights);

    if (!sky_) sky_ = std::make_unique<Sky>(scene_);
#ifndef PROJECT_SOURCE_DIR
#define PROJECT_SOURCE_DIR ""
#endif
    const std::string skyPath = std::string(PROJECT_SOURCE_DIR) + "/assets/sky/skyc.png";
    sky_->init(skyPath);
}

void App::loadDefaultCar() {
    CarSpec spec; // defaults point to aventador assets
    createCarFromSpec(spec);

    if (physics_) {
        physics_->setCarMesh(carMesh_);
        physics_->resetCar();
        physics_->setPowerupManager(powerupManager_.get());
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

    const game::BuiltCar built = game::buildCar(spec);
    carMesh_ = built.root;
    if (carMesh_) {
        scene_->add(carMesh_);
    }

    // Setup wheel animation
    if (!wheelAnimator_) wheelAnimator_ = std::make_unique<WheelAnimator>();
    wheelAnimator_->setWheels(built.wheels);
}

void App::run() {
    Clock clock;
    canvas_.animate([&] {
        try {
            float dt = clock.getDelta();

            // Line follower mode (override manual input if enabled)
            CarInput effectiveInput = input_;
            if (lineFollower_ && lineFollower_->isEnabled()) {
                auto autoInput = lineFollower_->update();
                if (autoInput.valid) {
                    // Override with autonomous driving inputs
                    effectiveInput.forward = autoInput.throttle > 0.1f;
                    effectiveInput.backward = autoInput.brake > 0.1f;

                    // Convert analog steering (-1 to 1) to boolean left/right
                    const float steerThreshold = 0.01f; // Even lower threshold
                    effectiveInput.left = autoInput.steer < -steerThreshold;
                    effectiveInput.right = autoInput.steer > steerThreshold;

                    // Debug steering conversion
                    static int steerDbg = 0;
                    if ((steerDbg++ % 60) == 0) {
                        printf("[App] Steer=%.4f L=%d R=%d Fwd=%d\n",
                               autoInput.steer, effectiveInput.left, effectiveInput.right, effectiveInput.forward);
                    }
                }
            }

            // Physics
            if (physics_) {
                if ((++indexFrameCounter_ % 10) == 0) physics_->updateIndex();
                physics_->applyInput(effectiveInput, dt);
                physics_->step(dt);
            }

            // Camera and streaming
            if (cameraController_) cameraController_->update(dt);
            if (streamer_ && carMesh_) streamer_->update(carMesh_->position);

            // Animate wheels
            if (wheelAnimator_ && carMesh_) {
                wheelAnimator_->update(carMesh_->position, carMesh_->rotation.y, effectiveInput, dt);
            }

            // Update powerups
            if (powerupManager_ && carMesh_) {
                // Check if jump was just activated (before update clears it)
                static bool wasJumpActive = false;

                auto activePowerup = powerupManager_->getActivePowerup();
                const bool isJumpActive = activePowerup.has_value() &&
                                         activePowerup->type == PowerupType::Jump;

                if (isJumpActive && !wasJumpActive && physics_) {
                    physics_->applyJumpForce(powerupManager_->getConfig().jumpForce);
                }
                wasJumpActive = isJumpActive;

                powerupManager_->update(carMesh_->position, carMesh_->rotation.y, dt);

                // Spawn powerups ahead of the car occasionally
                static float spawnTimer = 0.0f;
                spawnTimer += dt;
                if (spawnTimer > 5.0f) { // Spawn every 5 seconds
                    float spawnZ = carMesh_->position.z + 30.0f; // Spawn 30m ahead
                    float roadCenterX = envCfg_.curveAmp * std::sin(envCfg_.curveFreq * spawnZ);
                    powerupManager_->spawnRandomPowerup(spawnZ, roadCenterX);
                    spawnTimer = 0.0f;
                }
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
