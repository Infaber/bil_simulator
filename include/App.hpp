#pragma once

#include "Car.hpp"
#include "threepp/threepp.hpp"
#include "scene/Environment.hpp"
#include "physics/PhysicsWorld.hpp"
#include <memory>

// Forward declarations
class InputHandler;
class CameraController;
class TerrainStreamer;
struct CarSpec;
class Sky;
class WheelAnimator;
class LineFollowerMode;
class EngineAudio;
class CoinManager; // added

// Audio availability: use unified Audio.hpp header
#if __has_include(<threepp/audio/Audio.hpp>)
#include <threepp/audio/Audio.hpp>
#define THREEPP_AUDIO_AVAILABLE 1
#else
#define THREEPP_AUDIO_AVAILABLE 0
#endif

// App
// ---
// Main application class that orchestrates the driving game.
//
// Responsibilities:
//   - Initialize rendering, physics, and scene
//   - Handle input and update game state
//   - Coordinate camera, terrain streaming, and car physics
//   - Run the main game loop
//
// Architecture:
//   - Rendering: threepp (Three.js port for C++)
//   - Physics: Bullet Physics via PhysicsWorld
//   - Input: Keyboard via InputHandler
//   - Terrain: Procedural via TerrainStreamer
//
// Lifecycle:
//   1. Construction: Setup canvas, scene, input, physics
//   2. run(): Enter main loop, update at ~60 FPS
//   3. Destruction: Automatic cleanup of subsystems
class App {
public:
    App();
    ~App();

    /// Start the main game loop (blocks until window closes)
    void run();

private:
    // Application state
    enum class AppState { Playing, Victory };
    AppState state_{AppState::Playing};

    // Rendering core
    threepp::Canvas canvas_;
    threepp::GLRenderer renderer_;
    std::shared_ptr<threepp::Scene> scene_;
    std::shared_ptr<threepp::PerspectiveCamera> camera_;

    // Car and environment
    std::shared_ptr<threepp::Group> carMesh_;
    EnvironmentConfig envCfg_{};

    // Input state
    CarInput input_;
    std::shared_ptr<InputHandler> inputHandler_;

    // Game subsystems
    std::unique_ptr<CameraController> cameraController_;
    std::unique_ptr<TerrainStreamer> streamer_;
    std::unique_ptr<PhysicsWorld> physics_;
    std::unique_ptr<WheelAnimator> wheelAnimator_;
    std::unique_ptr<Sky> sky_;
    std::unique_ptr<class PowerupManager> powerupManager_;
    std::unique_ptr<LineFollowerMode> lineFollower_;
    std::unique_ptr<CoinManager> coinManager_; // added
    std::shared_ptr<threepp::Group> lights_; // dynamic lights group

    // HUD
    std::unique_ptr<threepp::HUD> hud_;
    std::shared_ptr<threepp::Text2D> coinText_;
    std::shared_ptr<threepp::Mesh> hudDebugBox_; // debug overlay
    std::shared_ptr<threepp::Mesh> coinIcon_; // coin icon sprite/quad
    int lastCoinCountHUD_{-1};
    // Victory overlay
    std::shared_ptr<threepp::Text2D> victoryText_;
    bool victoryShown_{false};

#if THREEPP_AUDIO_AVAILABLE
    std::shared_ptr<threepp::AudioListener> audioListener_;
    std::unique_ptr<EngineAudio> engineAudio_;
#endif

    // Update tracking
    int indexFrameCounter_{0};

    // Initialization
    void setupScene();

    void loadDefaultCar();
    void createCarFromSpec(const CarSpec& spec);
};
