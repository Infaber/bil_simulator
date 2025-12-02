#include "App.hpp"
#include "game/CarBuilder.hpp"
#include "game/PowerupManager.hpp"
#include "game/LineFollowerMode.hpp"
#include "scene/Lights.hpp"
#include "scene/CameraController.hpp"
#include "scene/WheelAnimator.hpp"
#include "scene/TerrainStreamer.hpp"
#include "scene/Sky.hpp"
#include "game/CoinManager.hpp"
#include "EngineAudio.hpp"
#include "InputHandler.hpp"
#include <cmath>
#include "game/HUDManager.hpp"

using namespace threepp;

App::App()
    : canvas_("Bilsimulator", {{"aa", 4}}),
      renderer_(canvas_.size()),
      scene_(Scene::create()),
      camera_(PerspectiveCamera::create(60, canvas_.aspect(), 0.5, 200000)) {

    renderer_.shadowMap().enabled = true;
    setupScene();

    inputHandler_ = std::make_shared<InputHandler>();
    canvas_.addKeyListener(*inputHandler_);

    inputHandler_->onForward = [this](bool p) { input_.forward = p; };
    inputHandler_->onBackward = [this](bool p) { input_.backward = p; };
    inputHandler_->onLeft = [this](bool p) { input_.left = p; };
    inputHandler_->onRight = [this](bool p) { input_.right = p; };
    inputHandler_->onDrift = [this](bool p) { input_.drift = p; };
    inputHandler_->onReset = [this]() { restartGame(); };
    inputHandler_->onCycleCamera = [this]() { if (cameraController_) cameraController_->cycleMode(); };
    inputHandler_->onUsePowerup = [this]() { if (powerupManager_) powerupManager_->activateHeldPowerup(); };
    inputHandler_->onToggleLineFollower = [this]() { if (lineFollower_) lineFollower_->setEnabled(!lineFollower_->isEnabled()); };

    canvas_.onWindowResize([this](WindowSize size) {
        camera_->aspect = size.aspect(); camera_->updateProjectionMatrix(); renderer_.setSize(size);
        if (hudManager_) hudManager_->resize(size.width(), size.height());
    });

#if THREEPP_AUDIO_AVAILABLE
    audioListener_ = std::make_shared<AudioListener>();
    camera_->add(audioListener_);
#endif

    loadDefaultCar();
}

App::~App() {
    lineFollower_.reset(); wheelAnimator_.reset(); cameraController_.reset();
#if THREEPP_AUDIO_AVAILABLE
    engineAudio_.reset(); audioListener_.reset();
#endif
    coinManager_.reset(); powerupManager_.reset(); streamer_.reset();
    sky_.reset(); hudManager_.reset(); physics_.reset();
    lights_.reset(); carMesh_.reset();
    scene_.reset(); camera_.reset();
}

void App::setupScene() {
    const Color skyColor = Color::skyblue;
    scene_->background = skyColor; renderer_.setClearColor(skyColor);

    envCfg_.roadWidth = 14.f; envCfg_.curveAmp = 6.f; envCfg_.curveFreq = 0.015f; envCfg_.roadSegment = 8.f;
    envCfg_.treeTargetHeight = 12.f; envCfg_.addBuildings = true;
    envCfg_.minBuildingsPerCell = 1; envCfg_.maxBuildingsPerCell = 4;
    envCfg_.addTrees = true; envCfg_.treeCount = 300;

    streamer_ = std::make_unique<TerrainStreamer>(*scene_, envCfg_);
    physics_ = std::make_unique<PhysicsWorld>(scene_, envCfg_);
    streamer_->setPhysics(physics_.get());
    powerupManager_ = std::make_unique<PowerupManager>(*scene_);
    coinManager_ = std::make_unique<CoinManager>(*scene_);

    auto lights = createLights(); lights_ = lights; scene_->add(lights);

    if (!sky_) sky_ = std::make_unique<Sky>(scene_);
#ifndef PROJECT_SOURCE_DIR
#define PROJECT_SOURCE_DIR ""
#endif
    sky_->init("");

    const auto rsz = renderer_.size();
    hudManager_ = std::make_unique<HUDManager>();
    hudManager_->init(std::string(PROJECT_SOURCE_DIR), rsz.width(), rsz.height());
}

void App::loadDefaultCar() {
    CarSpec spec; spec.scale = 1.4f;
    createCarFromSpec(spec);

    if (physics_) {
        physics_->setCarMesh(carMesh_); physics_->resetCar();
        physics_->setPowerupManager(powerupManager_.get());
    }

    camera_->position.set(0, 4.5f, 9.0f);
    camera_->lookAt(carMesh_ ? carMesh_->position : Vector3(0,0,0));
    cameraController_ = std::make_unique<CameraController>(camera_, carMesh_ ? carMesh_ : std::shared_ptr<Object3D>(), 9.0f, 4.5f, 3.f);
    if (cameraController_) cameraController_->setMode(CameraController::CameraMode::ThirdPersonBack);

#if THREEPP_AUDIO_AVAILABLE
    if (audioListener_ && carMesh_) {
        engineAudio_ = std::make_unique<EngineAudio>(audioListener_, carMesh_);
        if (physics_) physics_->setCollisionCallback([this]() { if (engineAudio_) engineAudio_->playCrash(); });
    }
#endif

    lineFollower_ = std::make_unique<LineFollowerMode>(camera_, renderer_, envCfg_, streamer_.get());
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

        if (damageCooldown_ > 0.f) damageCooldown_ -= dt;

        const int coinsNow = coinManager_ ? coinManager_->coinCount() : 0;
        if (state_ == AppState::Playing && coinsNow >= 20) {
            state_ = AppState::Victory;
            victoryElapsed_ = 0.f;
            victoryCameraTimer_ = 0.f;
            victoryCameraIndex_ = 0;
            if (hudManager_) {
                hudManager_->showVictory();
            }
            if (lineFollower_) lineFollower_->setEnabled(true);
            if (cameraController_) {
                cameraController_->setMode(CameraController::CameraMode::CinematicWheelSide);
            }
        }

        // Switch between cinematic cameras during victory
        if (state_ == AppState::Victory) {
            victoryElapsed_ += dt;
            victoryCameraTimer_ += dt;

            if (victoryCameraTimer_ >= 5.f && cameraController_) {
                victoryCameraTimer_ = 0.f;
                victoryCameraIndex_ = (victoryCameraIndex_ + 1) % 2;

                if (victoryCameraIndex_ == 0) {
                    cameraController_->setMode(CameraController::CameraMode::CinematicWheelSide);
                } else {
                    cameraController_->setMode(CameraController::CameraMode::CinematicFrontFacing);
                }
            }
        }

        if (state_ == AppState::Playing && physics_) {
            float dmg = physics_->popCollisionDamage();
            if (dmg > 0.f && damageCooldown_ <= 0.f) {
                health_ = std::max(0, health_ - static_cast<int>(std::round(dmg)));
                if (hudManager_) hudManager_->reportDamage(dmg);
                damageCooldown_ = 0.25f; lastHealthHUD_ = -1;
                if (health_ <= 0) { state_ = AppState::GameOver; if (hudManager_) hudManager_->showGameOver(); }
            }
        }

        CarInput effectiveInput = input_;
        if (state_ == AppState::GameOver) {
            effectiveInput = CarInput{}; // freeze on game over
        } else if (state_ == AppState::Victory) {
            // Drive under line follower during victory
            if (lineFollower_ && physics_) {
                auto autoInput = lineFollower_->update(*physics_, dt);
                if (autoInput.valid) {
                    effectiveInput = CarInput{};
                    effectiveInput.forward = autoInput.throttle > 0.1f;
                    effectiveInput.backward = autoInput.brake > 0.1f;
                    const float steerThreshold = 0.01f;
                    effectiveInput.left = autoInput.steer < -steerThreshold;
                    effectiveInput.right = autoInput.steer > steerThreshold;
                } else {
                    effectiveInput = CarInput{};
                }
            } else {
                effectiveInput = CarInput{};
            }
        } else if (lineFollower_ && lineFollower_->isEnabled() && physics_) {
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
        if (engineAudio_) engineAudio_->update(effectiveInput.forward);
#endif

        if (physics_) {
            if ((++indexFrameCounter_ % 10) == 0) physics_->updateIndex();
            physics_->applyInput(effectiveInput, dt); physics_->step(dt);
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

            static float spawnTimer = 0.0f; spawnTimer += dt;
            if (spawnTimer > 5.0f) {
                float spawnZ = carMesh_->position.z + 30.0f;
                float roadCenterX = envCfg_.curveAmp * std::sin(envCfg_.curveFreq * spawnZ);
                powerupManager_->spawnRandomPowerup(spawnZ, roadCenterX);
                spawnTimer = 0.0f;
            }
        }

        if (coinManager_ && carMesh_ && state_ != AppState::Victory) {
            coinManager_->update(carMesh_->position, dt);
            static float coinTimer = 0.f; coinTimer += dt;
            if (coinTimer > 2.5f) {
                float spawnZ = carMesh_->position.z + 25.0f;
                float roadCenterX = envCfg_.curveAmp * std::sin(envCfg_.curveFreq * spawnZ);
                coinManager_->spawnRandomCoin(spawnZ, roadCenterX);
                coinTimer = 0.f;
            }
        }

        if (sky_) sky_->update(camera_);
        if (carMesh_ && lights_) updateSunLight(lights_, carMesh_->position);

        renderer_.render(*scene_, *camera_);

        if (hudManager_) {
            int count = coinManager_ ? coinManager_->coinCount() : 0;
            if (count != lastCoinCountHUD_) { lastCoinCountHUD_ = count; hudManager_->setCoinCount(count); }
            if (health_ != lastHealthHUD_) { lastHealthHUD_ = health_; hudManager_->setHealth(health_); }
            if (physics_ && carMesh_) {
                // Compute longitudinal speed (project velocity onto car forward) and convert to m/s using a calibration factor
                btVector3 v = physics_->getCarLinearVelocity();
                btTransform tr; if (physics_->getCarTransform(tr)) {
                    btVector3 fwd = tr.getBasis().getColumn(2); fwd.setY(0); if (fwd.length2()>1e-6) fwd.normalize();
                    float unitsPerSec = std::fabs(v.dot(fwd));
                    constexpr float unitsToMeters = 0.5f; // calibration: 1 world unit = 0.5 m
                    hudManager_->setSpeed(unitsPerSec * unitsToMeters);
                }
            }
            hudManager_->tick(dt);
            hudManager_->render(renderer_);
        }
    });
}

void App::restartGame() {
    state_ = AppState::Playing; health_ = 100; damageCooldown_ = 0.f; lastHealthHUD_ = -1;

    if (coinManager_) coinManager_->reset();
    lastCoinCountHUD_ = -1; lastHealthHUD_ = -1; if (hudManager_) hudManager_->reset();

    if (powerupManager_) powerupManager_->reset();

    if (streamer_) {
        streamer_.reset();
        streamer_ = std::make_unique<TerrainStreamer>(*scene_, envCfg_);
        if (physics_) streamer_->setPhysics(physics_.get());
    }

    if (physics_) physics_->resetCar();

    camera_->position.set(0, 4.5f, 9.0f); camera_->lookAt(Vector3(0,0,0));
    if (cameraController_) cameraController_->setTarget(carMesh_ ? carMesh_ : std::shared_ptr<Object3D>());
    if (cameraController_) {
        cameraController_->setParams(9.0f, 4.5f, 3.f); // restore defaults
        cameraController_->setMode(CameraController::CameraMode::ThirdPersonBack);
    }
    if (lineFollower_) lineFollower_->setEnabled(false);
}
