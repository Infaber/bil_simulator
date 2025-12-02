/**
 * This class views the entire 3D driving game including:
 * Physics simulation (Bullet Physics)
 * 3D rendering (threepp/OpenGL)
 * Terrain streaming (infinite road generater)
 * Game systems (coins, powerups, HUD, AI line-following)
 * Audio (engine sounds, collision effects)
 */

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

/**
 * Initialize the application window, renderer, and input system.
 * Sets up a 3D scene with perspective camera and shadow mapping.
 */
App::App()
    : canvas_("Bilsimulator", {{"aa", 4}}),  // 4x anti-aliasing for smoother edges
      renderer_(canvas_.size()),
      scene_(Scene::create()),
      camera_(PerspectiveCamera::create(60, canvas_.aspect(), 0.5, 200000)) {  // Far plane = 200km for huge sky dome

    renderer_.shadowMap().enabled = true;  // Enable dynamic shadow casting
    setupScene();

    // Keyboard system
    inputHandler_ = std::make_shared<InputHandler>();
    canvas_.addKeyListener(*inputHandler_);

    // Binds input to car control state
    inputHandler_->onForward = [this](bool p) { input_.forward = p; };
    inputHandler_->onBackward = [this](bool p) { input_.backward = p; };
    inputHandler_->onLeft = [this](bool p) { input_.left = p; };
    inputHandler_->onRight = [this](bool p) { input_.right = p; };
    inputHandler_->onUsePowerup = [this]() { if (powerupManager_) powerupManager_->activateHeldPowerup(); };  // Space
    inputHandler_->onReset = [this]() { pendingReset_ = true; };  // R key
    inputHandler_->onCycleCamera = [this]() { if (cameraController_) cameraController_->cycleMode(); };  // C key
    inputHandler_->onToggleLineFollower = [this]() { if (lineFollower_) lineFollower_->setEnabled(!lineFollower_->isEnabled()); };  // L key for Line Follower mode

    // Updates camera aspect ratio
    canvas_.onWindowResize([this](WindowSize size) {
        camera_->aspect = size.aspect(); camera_->updateProjectionMatrix(); renderer_.setSize(size);
        if (hudManager_) hudManager_->resize(size.width(), size.height());
    });

#if THREEPP_AUDIO_AVAILABLE
    // 3D audio listener attached to camera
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

    // Configure the game environment and scene elements.
    // Sets up terrain, physics world, lighting, and game managers.
void App::setupScene() {
    const Color skyColor = Color::skyblue;
    scene_->background = skyColor; renderer_.setClearColor(skyColor);

    // Environment configuration for road generation
    // The road follows a sinus curve: x = amplitude * sin(frequency * z)
    envCfg_.roadWidth = 14.f;           // Width in world units
    envCfg_.curveAmp = 6.f;             // Max deviation from centerline
    envCfg_.curveFreq = 0.015f;         // How quickly road curves (radians per unit)
    envCfg_.roadSegment = 8.f;          // Length of each road chunk

    envCfg_.treeTargetHeight = 12.f;    // Typical tree height
    envCfg_.addBuildings = true;        // Spawn buildings
    envCfg_.minBuildingsPerCell = 1;
    envCfg_.maxBuildingsPerCell = 4;
    envCfg_.addTrees = true;
    envCfg_.treeCount = 300;            // Trees per visieble chunk

    // Infinite terrain streaming system
    streamer_ = std::make_unique<TerrainStreamer>(*scene_, envCfg_);

    // Bullet Physics world with gravity and collision detection
    physics_ = std::make_unique<PhysicsWorld>(scene_, envCfg_);
    streamer_->setPhysics(physics_.get());  // Link physics for collision

    // Game systems
    powerupManager_ = std::make_unique<PowerupManager>(*scene_);  // Jump/size powerups
    coinManager_ = std::make_unique<CoinManager>(*scene_);        // Collectible coins

    // Directional sunlight with shadows
    auto lights = createLights(); lights_ = lights; scene_->add(lights);

    // Procedural sky dome using Preetham atmospheric shader
    if (!sky_) sky_ = std::make_unique<Sky>(scene_);
#ifndef PROJECT_SOURCE_DIR
#define PROJECT_SOURCE_DIR ""
#endif
    sky_->init("");

    // HUD (coins, health, speed, damage flash)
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


  // Main game loop, runs every frame
  // Handles game state, input, physics, rendering, and UI updates.

void App::run() {
    Clock clock;
    canvas_.animate([&] {
        float dt = clock.getDelta();  // Delta time in seconds since last frame

        // Handle pending reset at the very start of the frame
        if (pendingReset_) {
            pendingReset_ = false;
            resetting_ = true;
            restartGame();
            return; // IMPORTANT: stop this frame entirely after restart
        }

        // If we are currently resetting, just render once and skip updates
        if (resetting_) {
            renderer_.render(*scene_, *camera_);
            return;
        }

        // Cooldown prevents damage spam from constant collisions
        if (damageCooldown_ > 0.f) damageCooldown_ -= dt;

        // Victory condition: collect 20 coins
        const int coinsNow = coinManager_ ? coinManager_->coinCount() : 0;
        if (state_ == AppState::Playing && coinsNow >= 20) {
            state_ = AppState::Victory;
            victoryElapsed_ = 0.f;
            victoryCameraTimer_ = 0.f;
            victoryCameraIndex_ = 0;
            if (hudManager_) {
                hudManager_->showVictory();
            }
            // Enable Line follower mode during victory cinematic
            if (lineFollower_) lineFollower_->setEnabled(true);
            // Start cinematic camera sequence
            if (cameraController_) {
                cameraController_->setMode(CameraController::CameraMode::CinematicWheelSide);
            }
        }

        // Cycle between two cinematic angles every 5 seconds during victory
        if (state_ == AppState::Victory) {
            victoryElapsed_ += dt;
            victoryCameraTimer_ += dt;

            if (victoryCameraTimer_ >= 5.f && cameraController_) {
                victoryCameraTimer_ = 0.f;
                victoryCameraIndex_ = (victoryCameraIndex_ + 1) % 2;

                if (victoryCameraIndex_ == 0) {
                    cameraController_->setMode(CameraController::CameraMode::CinematicWheelSide);  // Side wheel view
                } else {
                    cameraController_->setMode(CameraController::CameraMode::CinematicFrontFacing);  // Front view
                }
            }
        }

        // Collision damage system physics reports, converted to health loss
        if (state_ == AppState::Playing && physics_) {
            float dmg = physics_->popCollisionDamage();  // damage since last check
            if (dmg > 0.f && damageCooldown_ <= 0.f) {
                health_ = std::max(0, health_ - static_cast<int>(std::round(dmg)));
                if (hudManager_) hudManager_->reportDamage(dmg);  // damage indicator
                damageCooldown_ = 0.25f; lastHealthHUD_ = -1;
                // Game over when health depleted
                if (health_ <= 0) { state_ = AppState::GameOver; if (hudManager_) hudManager_->showGameOver(); }
            }
        }

        // Input routing based on game state
        CarInput effectiveInput = input_;
        if (state_ == AppState::GameOver) {
            effectiveInput = CarInput{}; // freeze on game over
        } else if (state_ == AppState::Victory) {
            // Drive (line follower) during victory cinematic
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
            // Manual Line follover mode (L key)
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
        // Update engine sounds based on throttle/brake input
        if (engineAudio_) engineAudio_->update(effectiveInput.forward);
#endif

        // Physics simulation
        if (physics_) {
            // Update for collision detection (every 10 frames)
            if ((++indexFrameCounter_ % 10) == 0) physics_->updateIndex();
            physics_->applyInput(effectiveInput, dt);  // Apply forces to car rigid body
            physics_->step(dt);                         // Bullet simulation
        }

        // Update camera position to follow car smoothly
        if (cameraController_) cameraController_->update(dt);

        // Infinite terrain
        if (streamer_ && carMesh_) streamer_->update(carMesh_->position);

        // Animate wheel rotation based on actual car velocity
        if (wheelAnimator_ && carMesh_ && physics_) {
            btVector3 vel = physics_->getCarLinearVelocity();
            // Calculate signed speed: positive when moving forward, negative when reversing
            float yaw = carMesh_->rotation.y;
            Vector3 forward(std::sin(yaw), 0, std::cos(yaw));
            float signedSpeed = vel.x() * forward.x + vel.z() * forward.z; // Dot product
            wheelAnimator_->update(carMesh_->position, carMesh_->rotation.y, signedSpeed, dt);
        }

        // Powerup system
        if (powerupManager_ && carMesh_) {
            // Apply a one-shot jump impulse when Jump is activated
            if (physics_ && powerupManager_->consumeJumpTrigger()) {
                physics_->applyJumpForce(powerupManager_->getConfig().jumpForce);
            }

            powerupManager_->update(carMesh_->position, carMesh_->rotation.y, dt);

            // Spawn new powerups ahead of player every 5 seconds
            static float spawnTimer = 0.0f; spawnTimer += dt;
            if (spawnTimer > 5.0f) {
                float spawnZ = carMesh_->position.z + 30.0f;  // 30 units ahead
                float roadCenterX = envCfg_.curveAmp * std::sin(envCfg_.curveFreq * spawnZ);  // Follow road curve
                powerupManager_->spawnRandomPowerup(spawnZ, roadCenterX);
                spawnTimer = 0.0f;
            }
        }

        // Coin spawning and collection stop spawning during victory
        if (coinManager_ && carMesh_ && state_ != AppState::Victory) {
            coinManager_->update(carMesh_->position, dt);  // Check collection of coins
            static float coinTimer = 0.f; coinTimer += dt;
            if (coinTimer > 2.5f) {
                float spawnZ = carMesh_->position.z + 25.0f;
                float roadCenterX = envCfg_.curveAmp * std::sin(envCfg_.curveFreq * spawnZ);
                coinManager_->spawnRandomCoin(spawnZ, roadCenterX);
                coinTimer = 0.f;
            }
        }

        // sky shader, update sun position for day/night cycle
        if (sky_) sky_->update(camera_);

        // Light follows car
        if (carMesh_ && lights_) updateSunLight(lights_, carMesh_->position);

        renderer_.render(*scene_, *camera_);

        // HUD overlay
        if (hudManager_) {
            int count = coinManager_ ? coinManager_->coinCount() : 0;
            if (count != lastCoinCountHUD_) { lastCoinCountHUD_ = count; hudManager_->setCoinCount(count); }
            if (health_ != lastHealthHUD_) { lastHealthHUD_ = health_; hudManager_->setHealth(health_); }

            // Calculate speedometer in m/s
            if (physics_ && carMesh_) {
                // get car velocity speed along forward vector
                btVector3 v = physics_->getCarLinearVelocity();
                btTransform tr; if (physics_->getCarTransform(tr)) {
                    btVector3 fwd = tr.getBasis().getColumn(2); fwd.setY(0); if (fwd.length2()>1e-6) fwd.normalize();
                    float unitsPerSec = std::fabs(v.dot(fwd));
                    constexpr float unitsToMeters = 0.3f; // Game units to meters conversion
                    hudManager_->setSpeed(unitsPerSec * unitsToMeters);
                }
            }
            hudManager_->tick(dt);       // Animate damage
            hudManager_->render(renderer_);  // Draw HUD text
        }
    });
}

void App::restartGame() {
    // Minimal reset: keep big systems alive, just reset control modes, car placement, and HUD.

    // Return game state to Playing so controls are active again
    state_ = AppState::Playing;

    // 1) Disable Line Follower mode
    if (lineFollower_) {
        lineFollower_->setEnabled(false);
    }

    // 2) Reset car transform/velocities inside physics world and sync visuals
    if (physics_) {
        physics_->resetCar();
        btTransform tr; if (physics_->getCarTransform(tr) && carMesh_) {
            const btVector3 o = tr.getOrigin();
            carMesh_->position.set(o.x(), o.y(), o.z());
            // Make camera immediately look at the reset position
            camera_->lookAt(carMesh_->position);
        }
    }

    // Clear any stale input so we restart neutral
    input_ = CarInput{};

    // 3) Reset coins, HUD, and player health
    if (coinManager_) {
        coinManager_->reset(); // sets internal coin count to 0
    }
    health_ = 100;
    if (hudManager_) {
        hudManager_->reset();
        hudManager_->setCoinCount(0); // show 0 coins immediately
        lastCoinCountHUD_ = -1;
        lastHealthHUD_ = -1;
    }

    // Clear damage cooldown so UI updates immediately next frame
    damageCooldown_ = 0.f;

    // End of reset: allow normal frames to resume
    resetting_ = false;
}
