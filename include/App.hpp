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
    enum class AppState { Playing };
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

    // Update tracking
    int indexFrameCounter_{0};

    // Initialization
    void setupScene();

    void loadDefaultCar();
    void createCarFromSpec(const CarSpec& spec);
};
