#pragma once

#include "Car.hpp"
#include "threepp/threepp.hpp"
#include "scene/Environment.hpp"
#include <memory>
#include "physics/CollisionSystem.hpp"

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

    Car car_;
    CarInput input_;

    std::shared_ptr<InputHandler> inputHandler_;
    std::unique_ptr<CameraController> cameraController_;
    std::unique_ptr<TerrainStreamer> streamer_; // streaming world
    std::unique_ptr<CarSelection> selection_;
    std::unique_ptr<Sky> sky_;
    std::unique_ptr<CollisionSystem> collision_; // BVH-based collisions

    AppState state_{AppState::Selecting};

    EnvironmentConfig envCfg_{}; // base config for environment creation

    // Simple collision parameters/state
    float carColliderRadius_{1.2f};
    float prevX_{0.f}, prevZ_{0.f};

    void setupScene();

    // Selection flow
    void startSelection();
    void confirmSelection();
    void createCarFromSpec(const CarSpec& spec);
};
