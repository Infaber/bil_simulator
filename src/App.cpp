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
#include "EngineAudio.hpp"
#include <cmath>
#include <iostream>

using namespace threepp;

App::App()
    : canvas_("Bilsimulator", {{"aa", 4}}),
      renderer_(canvas_.size()),
      scene_(Scene::create()),
      camera_(PerspectiveCamera::create(60, canvas_.aspect(), 0.1, 1500)) {

    renderer_.shadowMap().enabled = true;
    setupScene();

    inputHandler_ = std::make_shared<InputHandler>();
    canvas_.addKeyListener(*inputHandler_);

    inputHandler_->onForward = [this](bool pressed) { input_.forward = pressed; };
    inputHandler_->onBackward = [this](bool pressed) { input_.backward = pressed; };
    inputHandler_->onLeft = [this](bool pressed) { input_.left = pressed; };
    inputHandler_->onRight = [this](bool pressed) { input_.right = pressed; };
    inputHandler_->onDrift = [this](bool pressed) { input_.drift = pressed; };
    inputHandler_->onReset = [this]() { if (physics_) physics_->resetCar(); };
    inputHandler_->onCycleCamera = [this]() { if (cameraController_) cameraController_->cycleMode(); };
    inputHandler_->onUsePowerup = [this]() { if (powerupManager_) powerupManager_->activateHeldPowerup(); };
    inputHandler_->onToggleLineFollower = [this]() { if (lineFollower_) lineFollower_->setEnabled(!lineFollower_->isEnabled()); };

    canvas_.onWindowResize([this](WindowSize size) {
        camera_->aspect = size.aspect();
        camera_->updateProjectionMatrix();
        renderer_.setSize(size);
    });

#if THREEPP_AUDIO_AVAILABLE
    audioListener_ = std::make_shared<AudioListener>();
    camera_->add(audioListener_);
#endif

    loadDefaultCar();
}

App::~App() = default;

void App::setupScene() {
    const Color skyColor = Color::skyblue;
    scene_->background = skyColor;
    renderer_.setClearColor(skyColor);

    envCfg_.roadWidth = 14.f;
    envCfg_.curveAmp = 6.f;
    envCfg_.curveFreq = 0.015f;
    envCfg_.roadSegment = 8.f;
    envCfg_.treeTargetHeight = 12.f;
    envCfg_.addBuildings = true;
    envCfg_.minBuildingsPerCell = 1;
    envCfg_.maxBuildingsPerCell = 4;
    envCfg_.addTrees = true;
    envCfg_.treeCount = 300;

    streamer_ = std::make_unique<TerrainStreamer>(*scene_, envCfg_);
    physics_ = std::make_unique<PhysicsWorld>(scene_, envCfg_);
    powerupManager_ = std::make_unique<PowerupManager>(*scene_);

    auto lights = createLights();
    lights_ = lights; // store for updates
    scene_->add(lights);

    if (!sky_) sky_ = std::make_unique<Sky>(scene_);
#ifndef PROJECT_SOURCE_DIR
#define PROJECT_SOURCE_DIR ""
#endif
    const std::string skyPath = std::string(PROJECT_SOURCE_DIR) + "/assets/sky/skyc.png";
    sky_->init(skyPath);
}

void App::loadDefaultCar() {
    CarSpec spec;
    createCarFromSpec(spec);

    if (physics_) {
        physics_->setCarMesh(carMesh_);
        physics_->resetCar();
        physics_->setPowerupManager(powerupManager_.get());
    }


    camera_->position.set(0, 4.5f, 9.0f);
    camera_->lookAt(carMesh_ ? carMesh_->position : Vector3(0,0,0));
    cameraController_ = std::make_unique<CameraController>(camera_, carMesh_ ? carMesh_ : std::shared_ptr<Object3D>(), 9.0f, 4.5f, 3.f);
    if (cameraController_) cameraController_->setMode(CameraController::CameraMode::ThirdPersonBack);

#if THREEPP_AUDIO_AVAILABLE
    if (audioListener_ && carMesh_) {
        engineAudio_ = std::make_unique<EngineAudio>(audioListener_, carMesh_);

        // Wire up crash sound to physics collisions
        if (physics_) {
            physics_->setCollisionCallback([this]() {
                if (engineAudio_) {
                    engineAudio_->playCrash();
                }
            });
        }
    }
#endif

    // Create line follower after environment config is known
    lineFollower_ = std::make_unique<LineFollowerMode>(camera_, renderer_, envCfg_);
}

void App::createCarFromSpec(const CarSpec& spec) {
    if (carMesh_ && carMesh_->parent) carMesh_->parent->remove(*carMesh_);
    const game::BuiltCar built = game::buildCar(spec);
    carMesh_ = built.root;
    if (carMesh_) scene_->add(carMesh_);
    if (!wheelAnimator_) wheelAnimator_ = std::make_unique<WheelAnimator>();
    wheelAnimator_->setWheels(built.wheels);
}

void App::run() {
    Clock clock;
    canvas_.animate([&] {
        float dt = clock.getDelta();

        CarInput effectiveInput = input_;
        if (lineFollower_ && lineFollower_->isEnabled() && physics_) {
            auto autoInput = lineFollower_->update(*physics_, dt);
            if (autoInput.valid) {
                effectiveInput.forward = autoInput.throttle > 0.1f;
                effectiveInput.backward = autoInput.brake > 0.1f;
                const float steerThreshold = 0.01f;
                effectiveInput.left = autoInput.steer < -steerThreshold;
                effectiveInput.right = autoInput.steer > steerThreshold;
            }
        }

#if THREEPP_AUDIO_AVAILABLE
        if (engineAudio_) {
            engineAudio_->update(effectiveInput.forward);
        }
#endif

        if (physics_) {
            if ((++indexFrameCounter_ % 10) == 0) physics_->updateIndex();
            physics_->applyInput(effectiveInput, dt);
            physics_->step(dt);
        }

        if (cameraController_) cameraController_->update(dt);
        if (streamer_ && carMesh_) streamer_->update(carMesh_->position);
        if (wheelAnimator_ && carMesh_) wheelAnimator_->update(carMesh_->position, carMesh_->rotation.y, effectiveInput, dt);
        if (powerupManager_ && carMesh_) {
            static bool wasJumpActive = false;
            auto activePowerup = powerupManager_->getActivePowerup();
            const bool isJumpActive = activePowerup.has_value() && activePowerup->type == PowerupType::Jump;
            if (isJumpActive && !wasJumpActive && physics_) physics_->applyJumpForce(powerupManager_->getConfig().jumpForce);
            wasJumpActive = isJumpActive;
            powerupManager_->update(carMesh_->position, carMesh_->rotation.y, dt);
            static float spawnTimer = 0.0f;
            spawnTimer += dt;
            if (spawnTimer > 5.0f) {
                float spawnZ = carMesh_->position.z + 30.0f;
                float roadCenterX = envCfg_.curveAmp * std::sin(envCfg_.curveFreq * spawnZ);
                powerupManager_->spawnRandomPowerup(spawnZ, roadCenterX);
                spawnTimer = 0.0f;
            }
        }
        if (sky_) sky_->update(camera_);

        if (carMesh_ && lights_) updateSunLight(lights_, carMesh_->position);

        renderer_.render(*scene_, *camera_);
    });
}
