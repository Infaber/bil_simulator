#include "App.hpp"
#include "game/CarBuilder.hpp"
#include "scene/Lights.hpp"
#include "scene/CameraController.hpp"
#include "InputHandler.hpp"
#include "scene/TerrainStreamer.hpp"
#include "game/CarSelection.hpp"
#include "game/CarSpec.hpp"
#include "scene/Sky.hpp"
#include <cmath>

using namespace threepp;

// Removed heavy helpers and loaders: now delegated to CarBuilder

App::App()
    : canvas_("Bilsimulator", {{"aa", 4}}),
      renderer_(canvas_.size()),
      scene_(Scene::create()),
      camera_(PerspectiveCamera::create(60, canvas_.aspect(), 0.1, 1500)) {

    renderer_.shadowMap().enabled = true;

    setupScene();

    inputHandler_ = std::make_shared<InputHandler>();
    canvas_.addKeyListener(*inputHandler_);

    // Driving mapping (only used in Playing state)
    inputHandler_->onForward  = [this](bool v) { if (state_ == AppState::Playing) input_.forward  = v; };
    inputHandler_->onBackward = [this](bool v) { if (state_ == AppState::Playing) input_.backward = v; };
    inputHandler_->onLeft     = [this](bool v) { if (state_ == AppState::Playing) input_.left     = v; };
    inputHandler_->onRight    = [this](bool v) { if (state_ == AppState::Playing) input_.right    = v; };
    inputHandler_->onReset    = [this]()      { if (state_ == AppState::Playing && physics_) physics_->resetCar(); };

    // Camera control: single-button cycling on Q
    inputHandler_->onCycleCamera = [this]() { if (state_ == AppState::Playing && cameraController_) cameraController_->cycleMode(); };

    // Selection controls (cycle cars)
    inputHandler_->onSelectPrev = [this]() { if (state_ == AppState::Selecting && selection_) selection_->prev(); };
    inputHandler_->onSelectNext = [this]() { if (state_ == AppState::Selecting && selection_) selection_->next(); };
    inputHandler_->onSelectConfirm = [this]() { if (state_ == AppState::Selecting) confirmSelection(); };

    // Window resize: update renderer & camera
    canvas_.onWindowResize([&](WindowSize size) {
        camera_->aspect = size.aspect();
        camera_->updateProjectionMatrix();
        renderer_.setSize(size);
    });

    // Start in selection mode
    startSelection();
}

App::~App() = default;

void App::setupScene() {
    // Default background (gameplay)
    scene_->background = Color::skyblue;
    renderer_.setClearColor(Color::skyblue);

    // Configure base environment generation parameters used by the streamer
    envCfg_.roadWidth = 14.f;
    envCfg_.curveAmp = 6.f;
    envCfg_.curveFreq = 0.015f;
    envCfg_.roadSegment = 8.f;
    envCfg_.addBuildings = true;
    envCfg_.minBuildingsPerCell = 1;
    envCfg_.maxBuildingsPerCell = 4;
    envCfg_.addTrees = true;
    envCfg_.treeCount = 300;

    // Initialize streaming world: dynamically generates chunks around the car
    streamer_ = std::make_unique<TerrainStreamer>(*scene_, envCfg_);

    // Initialize Bullet physics world operating on scene obstacles and car
    physics_ = std::make_unique<PhysicsWorld>(scene_, envCfg_);

    // Lights
    auto lights = createLights();
    scene_->add(lights);

    // Sky: textured dome that follows the camera
    if (!sky_) sky_ = std::make_unique<Sky>(scene_);
#ifndef PROJECT_SOURCE_DIR
#define PROJECT_SOURCE_DIR ""
#endif
    sky_->init(std::string(PROJECT_SOURCE_DIR) + "/assets/sky/skyc.png");
}

void App::startSelection() {
    // Clear any existing car mesh/controller
    if (cameraController_) cameraController_.reset();
    if (carMesh_ && carMesh_->parent) {
        carMesh_->parent->remove(*carMesh_);
        carMesh_.reset();
    }
    wheels_.clear();
    lastCarPos_.set(0,0,0);

    // Ensure normal background and sky are visible in selection
    scene_->background = Color::skyblue;
    renderer_.setClearColor(Color::skyblue);
    if (sky_) sky_->setVisible(true);

    // Camera static view for selection
    camera_->position.set(0, 5, 10);
    camera_->lookAt(0, 0.3f, 0);

    if (!selection_) selection_ = std::make_unique<CarSelection>(scene_);
    selection_->show();
    state_ = AppState::Selecting;
}

void App::confirmSelection() {
    if (!selection_) return;
    const CarSpec& spec = selection_->currentSpec();
    selection_->hide();

    createCarFromSpec(spec);

    // Provide physics with the car visual and reset to origin
    if (physics_) {
        physics_->setCarMesh(carMesh_);
        physics_->resetCar();
    }

    // Camera follows car via CameraController (closer and a bit lower)
    camera_->position.set(0, 4.5f, 9.0f);
    camera_->lookAt(carMesh_->position);
    cameraController_ = std::make_unique<CameraController>(camera_, carMesh_, 9.0f, 4.5f, 3.f);

    state_ = AppState::Playing;
}

void App::createCarFromSpec(const CarSpec& spec) {
    // Remove previous mesh if any
    if (carMesh_ && carMesh_->parent) {
        carMesh_->parent->remove(*carMesh_);
    }

    // Delegate building to CarBuilder
    const game::BuiltCar built = game::buildCar(spec);
    carMesh_ = built.root;
    if (carMesh_) scene_->add(carMesh_);

    // Populate wheel refs
    wheels_.clear();
    wheels_.reserve(built.wheels.size());
    for (const auto& w : built.wheels) {
        threepp::Object3D* pivot;
        threepp::Vector3 axis;
        float radius;
        std::tie(pivot, axis, radius) = w;
        wheels_.push_back(WheelRef{pivot, axis, radius, 0.0f});
    }

    lastCarPos_.copy(carMesh_ ? carMesh_->position : Vector3(0,0,0));
}

void App::run() {
    Clock clock;
    canvas_.animate([&] {
        float dt = clock.getDelta();

        if (state_ == AppState::Selecting) {
            if (selection_) selection_->update(dt);
            if (sky_) sky_->update(camera_);
            renderer_.render(*scene_, *camera_);
            return;
        }

        // Playing: simulate physics-driven car
        if (physics_) {
            // Throttle heavy obstacle reindexing to every 10th frame
            if ((++indexFrameCounter_ % 10) == 0) physics_->updateIndex();
            physics_->applyInput(input_, dt);
            physics_->step(dt);
        }

        // Update camera controller after motion
        if (cameraController_) cameraController_->update(dt);

        // Stream terrain around the car's current position each frame
        if (streamer_ && carMesh_) streamer_->update(carMesh_->position);

        // Wheel spin animation based on car displacement along ground
        if (carMesh_ && !wheels_.empty()) {
            Vector3 cur = carMesh_->position;
            Vector3 delta = cur.clone().sub(lastCarPos_);
            float planarDist = std::sqrt(delta.x * delta.x + delta.z * delta.z);
            float yaw = carMesh_->rotation.y;
            Vector3 fwd(std::sin(yaw), 0, std::cos(yaw));
            float proj = delta.dot(fwd);
            float sign = (proj >= 0.0f) ? 1.0f : -1.0f;
            if (planarDist > 1e-6f) {
                for (auto& w : wheels_) {
                    if (!w.pivot || w.radius <= 1e-4f) continue;
                    float dTheta = sign * (planarDist / w.radius) * wheelSpinScale_;
                    // Clamp to avoid extreme rotation in a single frame (e.g., hitches)
                    const float maxStep = 2.0f * math::PI;
                    if (dTheta > maxStep) dTheta = maxStep; else if (dTheta < -maxStep) dTheta = -maxStep;
                    w.rot += dTheta;
                    // Incrementally rotate around the wheel's local spin axis to avoid orbiting
                    w.pivot->rotateOnAxis(w.axisWorld, -dTheta);
                }
            }
            lastCarPos_.copy(cur);
        }

        if (sky_) sky_->update(camera_);
        renderer_.render(*scene_, *camera_);
    });
}
