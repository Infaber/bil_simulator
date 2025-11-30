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
#include "game/CoinManager.hpp"
#include <threepp/objects/HUD.hpp>
#include <threepp/objects/Text.hpp>
#include <threepp/loaders/FontLoader.hpp>
#include <threepp/loaders/TextureLoader.hpp>
#include <cmath>
#include <iostream>

using namespace threepp;

App::App()
    : canvas_("Bilsimulator", {{"aa", 4}}),
      renderer_(canvas_.size()),
      scene_(Scene::create()),
      camera_(PerspectiveCamera::create(60, canvas_.aspect(), 0.5, 200000)) { // far must exceed skyRadius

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
        if (hud_) hud_->setSize({size.width(), size.height()});
    });

#if THREEPP_AUDIO_AVAILABLE
    audioListener_ = std::make_shared<AudioListener>();
    camera_->add(audioListener_);
#endif

    loadDefaultCar();
}

App::~App() {
    // Explicit cleanup in correct order to avoid access violations
    // Stop any ongoing operations first
    lineFollower_.reset();
    wheelAnimator_.reset();
    cameraController_.reset();

    // Clear audio before removing objects
#if THREEPP_AUDIO_AVAILABLE
    engineAudio_.reset();
    audioListener_.reset();
#endif

    // Clear game systems that reference scene/physics
    coinManager_.reset();
    powerupManager_.reset();
    streamer_.reset();  // Must go before physics_ (holds physics pointer)

    // Clear sky and HUD
    sky_.reset();
    hud_.reset();

    // Clear physics last (other systems reference it)
    physics_.reset();

    // Clear scene objects
    victoryText_.reset();
    coinText_.reset();
    coinIcon_.reset();
    hudDebugBox_.reset();
    lights_.reset();
    carMesh_.reset();

    // Finally clear scene and camera
    scene_.reset();
    camera_.reset();
}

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
    streamer_->setPhysics(physics_.get());
    powerupManager_ = std::make_unique<PowerupManager>(*scene_);
    coinManager_ = std::make_unique<CoinManager>(*scene_);

    auto lights = createLights();
    lights_ = lights; // store for updates
    scene_->add(lights);

    if (!sky_) sky_ = std::make_unique<Sky>(scene_);
#ifndef PROJECT_SOURCE_DIR
#define PROJECT_SOURCE_DIR ""
#endif
    sky_->init("");

    // Simple HUD for coins
    const auto rsz = renderer_.size();
    hud_ = std::make_unique<HUD>(std::pair<int,int>{rsz.width(), rsz.height()});
    auto font = FontLoader().defaultFont();
    TextGeometry::Options textOpts(font, 28.f, 3); // bigger font size
    coinText_ = Text2D::create(textOpts, "0");
    coinText_->setColor(Color::gold);
    // Coin icon (bigger) and centered layout
    try {
        auto coinTex = TextureLoader().load(std::string(PROJECT_SOURCE_DIR) + "/assets/coin/CoinPic.png");
        if (coinTex) {
            auto iconGeo = PlaneGeometry::create(48.f, 48.f); // bigger icon
            auto iconMat = MeshBasicMaterial::create();
            iconMat->map = coinTex;
            iconMat->transparent = true;
            coinIcon_ = Mesh::create(iconGeo, iconMat);
            // Center top: icon slightly left of center
            hud_->add(*coinIcon_, HUD::Options().setVerticalAlignment(HUD::VerticalAlignment::TOP)
                                         .setHorizontalAlignment(HUD::HorizontalAlignment::CENTER)
                                         .setNormalizedPosition({0.5f,1.f})
                                         .setMargin({-30,8}));
        }
    } catch (...) {}
    // Text just to the right of icon
    hud_->add(coinText_, HUD::Options().setVerticalAlignment(HUD::VerticalAlignment::TOP)
                                .setHorizontalAlignment(HUD::HorizontalAlignment::CENTER)
                                .setNormalizedPosition({0.5f,1.f})
                                .setMargin({30,14}));

    // Victory text (hidden initially)
    TextGeometry::Options victoryOpts(font, 84.f, 8); // bigger victory font
    victoryText_ = Text2D::create(victoryOpts, "VICTORY!");
    victoryText_->setColor(Color::white);
    hud_->add(victoryText_, HUD::Options().setVerticalAlignment(HUD::VerticalAlignment::CENTER)
                                   .setHorizontalAlignment(HUD::HorizontalAlignment::CENTER)
                                   .setNormalizedPosition({0.5f,0.5f}));
    victoryText_->visible = false;

    // Removed tint overlay as requested
}

void App::loadDefaultCar() {
    CarSpec spec;
    spec.scale = 1.4f;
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

        // If victory reached, keep overlay and stop gameplay updates
        const int coinsNow = coinManager_ ? coinManager_->coinCount() : 0;
        if (state_ == AppState::Playing && coinsNow >= 20) {
            state_ = AppState::Victory;
            victoryShown_ = true;
            if (victoryText_) {
                victoryText_->visible = true;
                hud_->needsUpdate(*victoryText_);
            }
        }

        CarInput effectiveInput = input_;
        if (state_ == AppState::Victory) {
            // Freeze physics and ignore input while showing victory
            effectiveInput = CarInput{};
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
        if (engineAudio_) {
            engineAudio_->update(effectiveInput.forward);
        }
#endif

        if (physics_) {
            if (state_ != AppState::Victory) {
                if ((++indexFrameCounter_ % 10) == 0) physics_->updateIndex();
                physics_->applyInput(effectiveInput, dt);
                physics_->step(dt);
            }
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
        // Coins: update and spawn occasionally only while playing
        if (coinManager_ && carMesh_ && state_ != AppState::Victory) {
            coinManager_->update(carMesh_->position, dt);
            static float coinTimer = 0.f;
            coinTimer += dt;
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

        // Update HUD coin text (only on change)
        if (hud_) {
            int count = coinManager_ ? coinManager_->coinCount() : 0;
            if (count != lastCoinCountHUD_ && coinText_) {
                coinText_->setText(std::to_string(count));
                hud_->needsUpdate(*coinText_);
                lastCoinCountHUD_ = count;
            }
            if (coinIcon_) hud_->needsUpdate(*coinIcon_);
            if (victoryText_) hud_->needsUpdate(*victoryText_);
            const bool prevAutoClear = renderer_.autoClear;
            const bool prevAutoClearColor = renderer_.autoClearColor;
            renderer_.autoClear = false;
            renderer_.autoClearColor = false;
            hud_->apply(renderer_);
            renderer_.autoClearColor = prevAutoClearColor;
            renderer_.autoClear = prevAutoClear;
        }
    });
}
