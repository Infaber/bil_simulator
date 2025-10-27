#pragma once

#include "Car.hpp"
#include "threepp/threepp.hpp"
#include "scene/Environment.hpp"
#include <memory>
#include "physics/PhysicsWorld.hpp"

class InputHandler; // forward decl
class CameraController; // forward decl
class TerrainStreamer; // forward decl
class CarSelection; // forward decl
struct CarSpec; // forward decl
class Sky; // forward decl

class App /* no longer a KeyListener */ {
public:
    App();
    ~App();
    void run();

private:
    enum class AppState { Selecting, Playing };

    threepp::Canvas canvas_;
    threepp::GLRenderer renderer_;
    std::shared_ptr<threepp::Scene> scene_;
    std::shared_ptr<threepp::PerspectiveCamera> camera_;
    std::shared_ptr<threepp::Group> carMesh_;


    CarInput input_;

    std::shared_ptr<InputHandler> inputHandler_;
    std::unique_ptr<CameraController> cameraController_;
    std::unique_ptr<TerrainStreamer> streamer_; // streaming world
    std::unique_ptr<CarSelection> selection_;
    std::unique_ptr<Sky> sky_;

    // Bullet physics world driving the car and collisions
    std::unique_ptr<PhysicsWorld> physics_;

    AppState state_{AppState::Selecting};

    EnvironmentConfig envCfg_{}; // base config for environment creation

    // Wheel animation state (per wheel): rotate a pivot at the wheel center around a world-axis
    struct WheelRef {
        threepp::Object3D* pivot{nullptr};
        threepp::Vector3 axisWorld{1,0,0}; // normalized
        float radius{0.35f};               // meters in scene units
        float rot{0.0f};                   // accumulated rotation radians
    };
    std::vector<WheelRef> wheels_;
    float wheelSpinScale_{6.0f}; // visual multiplier (higher = faster spin)
    threepp::Vector3 lastCarPos_{0,0,0};
    int indexFrameCounter_{0}; // throttle physics->updateIndex calls

    void setupScene();

    // Selection flow
    void startSelection();
    void confirmSelection();
    void createCarFromSpec(const CarSpec& spec);
};
