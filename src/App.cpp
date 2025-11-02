#include "App.hpp"
#include "game/CarBuilder.hpp"
#include "scene/Lights.hpp"
#include "scene/CameraController.hpp"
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

    std::cout << "[App] Canvas and renderer initialized" << std::endl;
    renderer_.shadowMap().enabled = true;

    setupScene();
    std::cout << "[App] Scene set up" << std::endl;

    inputHandler_ = std::make_shared<InputHandler>();
    canvas_.addKeyListener(*inputHandler_);

    // Driving mapping
    inputHandler_->onForward  = [this](bool v) { input_.forward  = v; };
    inputHandler_->onBackward = [this](bool v) { input_.backward = v; };
    inputHandler_->onLeft     = [this](bool v) { input_.left     = v; };
    inputHandler_->onRight    = [this](bool v) { input_.right    = v; };
    inputHandler_->onReset    = [this]()      { if (physics_) physics_->resetCar(); };
    inputHandler_->onCycleCamera = [this]() { if (cameraController_) cameraController_->cycleMode(); };

    // Window resize
    canvas_.onWindowResize([&](WindowSize size) {
        camera_->aspect = size.aspect();
        camera_->updateProjectionMatrix();
        renderer_.setSize(size);
    });

    // Load a default car immediately and start playing
    loadDefaultCar();
    std::cout << "[App] Default car loaded" << std::endl;
}

App::~App() = default;

void App::setupScene() {
    scene_->background = Color::skyblue;
    renderer_.setClearColor(Color::skyblue);

    envCfg_.roadWidth = 14.f;
    envCfg_.curveAmp = 6.f;
    envCfg_.curveFreq = 0.015f;
    envCfg_.roadSegment = 8.f;
    envCfg_.addBuildings = true;
    envCfg_.minBuildingsPerCell = 1;
    envCfg_.maxBuildingsPerCell = 4;
    envCfg_.addTrees = true;
    envCfg_.treeCount = 300;

    streamer_ = std::make_unique<TerrainStreamer>(*scene_, envCfg_);
    physics_ = std::make_unique<PhysicsWorld>(scene_, envCfg_);

    auto lights = createLights();
    scene_->add(lights);

    if (!sky_) sky_ = std::make_unique<Sky>(scene_);
#ifndef PROJECT_SOURCE_DIR
#define PROJECT_SOURCE_DIR ""
#endif
    const std::string skyPath = std::string(PROJECT_SOURCE_DIR) + "/assets/sky/skyc.png";
    std::cout << "[App] Initializing sky: " << skyPath << std::endl;
    sky_->init(skyPath);
}

void App::loadDefaultCar() {
    CarSpec spec; // defaults point to aventador assets
    createCarFromSpec(spec);

    if (physics_) {
        physics_->setCarMesh(carMesh_);
        physics_->resetCar();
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

    std::cout << "[App] Building car: " << spec.name << std::endl;
    const game::BuiltCar built = game::buildCar(spec);
    carMesh_ = built.root;
    if (carMesh_) {
        scene_->add(carMesh_);
        Box3 bx; bx.setFromObject(*carMesh_); Vector3 size; bx.getSize(size);
        std::cout << "[App] Car mesh added. Bounds size: (" << size.x << ", " << size.y << ", " << size.z << ")" << std::endl;
    } else {
        std::cout << "[App] Car mesh is null (fallback?)" << std::endl;
    }

    // Populate wheel refs
    wheels_.clear();
    wheels_.reserve(built.wheels.size());
    for (const auto& w : built.wheels) {
        threepp::Object3D* pivot; threepp::Vector3 axisLocal; float radius;
        std::tie(pivot, axisLocal, radius) = w;
        wheels_.push_back(WheelRef{pivot, axisLocal, radius, 0.0f});
    }
    std::cout << "[App] Wheels: " << wheels_.size() << std::endl;

    lastCarPos_.copy(carMesh_ ? carMesh_->position : Vector3(0,0,0));
}

void App::run() {
    Clock clock;
    std::cout << "[App] Entering main loop" << std::endl;
    canvas_.animate([&] {
        try {
            float dt = clock.getDelta();

            // Physics
            if (physics_) {
                if ((++indexFrameCounter_ % 10) == 0) physics_->updateIndex();
                physics_->applyInput(input_, dt);
                physics_->step(dt);
            }

            // Camera and streaming
            if (cameraController_) cameraController_->update(dt);
            if (streamer_ && carMesh_) streamer_->update(carMesh_->position);

            // Wheel spin: movement-based + input-based (spin when accelerating/braking)
            if (carMesh_ && !wheels_.empty()) {
                Vector3 cur = carMesh_->position;
                Vector3 delta = cur.clone().sub(lastCarPos_);
                float planarDist = std::sqrt(delta.x * delta.x + delta.z * delta.z);
                float yaw = carMesh_->rotation.y;
                Vector3 fwd(std::sin(yaw), 0, std::cos(yaw));
                float proj = delta.dot(fwd);
                float moveSign = (proj >= 0.0f) ? 1.0f : -1.0f;

                // Input-driven spin component
                constexpr float kAccelSpinRate = 6.0f; // rad/s when held
                float inputSpin = 0.0f;
                if (input_.forward) inputSpin += kAccelSpinRate * dt;
                if (input_.backward) inputSpin -= kAccelSpinRate * dt;

                for (auto& w : wheels_) {
                    if (!w.pivot || w.radius <= 1e-4f) continue;
                    float dTheta = 0.0f;
                    if (planarDist > 1e-6f) {
                        dTheta += moveSign * (planarDist / w.radius) * wheelSpinScale_;
                    }
                    dTheta += inputSpin; // add visual spin when accelerating/braking
                    const float maxStep = 2.0f * math::PI;
                    if (dTheta > maxStep) dTheta = maxStep; else if (dTheta < -maxStep) dTheta = -maxStep;
                    w.rot += dTheta;
                    w.pivot->rotateOnAxis(w.axisLocal, -dTheta);
                }
                lastCarPos_.copy(cur);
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
