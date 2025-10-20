#pragma once

#include "Car.hpp"
#include "threepp/threepp.hpp"
#include "scene/Environment.hpp"
#include <memory>

class InputHandler; // forward decl
class CameraController; // forward decl
class TerrainStreamer; // forward decl

class App /* no longer a KeyListener */ {
public:
    App();
    ~App();
    void run();

private:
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

    EnvironmentConfig envCfg_{}; // base config for environment creation

    void setupScene();
};
