#include "App.hpp"
#include "threepp/loaders/OBJLoader.hpp"
#include "scene/Lights.hpp"
#include "scene/CameraController.hpp"
#include "InputHandler.hpp"
#include "scene/TerrainStreamer.hpp"
#include "game/CarSelection.hpp"
#include "game/CarSpec.hpp"
#include "scene/Sky.hpp"
#include <filesystem>
#include <iostream>
#include <algorithm>
#include <threepp/math/Box3.hpp>

using namespace threepp;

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
    inputHandler_->onReset    = [this]()      { if (state_ == AppState::Playing) car_.reset();        };

    // Camera controls (guarded by state)
    inputHandler_->onLookBack = [this](bool v) { if (state_ == AppState::Playing && cameraController_) cameraController_->setLookBack(v); };
    inputHandler_->onToggleCamera = [this]() { if (state_ == AppState::Playing && cameraController_) cameraController_->togglePerspective(); };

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

    // Initialize collision system (BVH-based) operating on scene obstacles
    collision_ = std::make_unique<CollisionSystem>(scene_);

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

    // Camera follows car via CameraController (closer and a bit lower)
    camera_->position.set(0, 4.5f, 9.0f);
    camera_->lookAt(carMesh_->position);
    cameraController_ = std::make_unique<CameraController>(camera_, carMesh_, 9.0f, 4.5f, 3.f);

    state_ = AppState::Playing;
}

void App::createCarFromSpec(const CarSpec& spec) {
    // Reset car state; tuning comes from Car.hpp defaults
    car_.reset();

    // Remove previous mesh if any
    if (carMesh_ && carMesh_->parent) {
        carMesh_->parent->remove(*carMesh_);
    }

#ifndef PROJECT_SOURCE_DIR
#define PROJECT_SOURCE_DIR ""
#endif
    const std::string objPath = std::string(PROJECT_SOURCE_DIR) + "/" + spec.modelPath;

    // Diagnostics
    std::cout << "[Car] Loading OBJ: " << objPath << std::endl;
    if (!std::filesystem::exists(objPath)) {
        std::cout << "[Car] OBJ not found, falling back to simple box." << std::endl;
    }

    // Try to load model; fall back to simple box with color
    try {
        if (!std::filesystem::exists(objPath)) throw std::runtime_error("obj not found");

        threepp::OBJLoader loader;
        carMesh_ = loader.load(objPath);

        // Determine scale: for discovered cars under assets/cars/*, auto-scale to target length; otherwise legacy 0.01
        const bool isDiscovered = (spec.modelPath.find("assets/cars/") != std::string::npos);
        float uniformScale = 0.01f; // legacy default
        if (isDiscovered) {
            // Compute unscaled bounding box
            auto prevScale = carMesh_->scale;
            carMesh_->scale.set(1, 1, 1);
            threepp::Box3 box;
            box.setFromObject(*carMesh_);
            threepp::Vector3 size;
            box.getSize(size);
            float maxDim = std::max({size.x, size.y, size.z});
            if (maxDim <= 0.00001f || !std::isfinite(maxDim)) {
                // Fallback to legacy if invalid
                uniformScale = 0.01f;
            } else {
                // Aim for ~4.5m overall size (length or max dim)
                const float target = 4.5f;
                uniformScale = target / maxDim;
            }
            carMesh_->scale.copy(prevScale);
        }

        // Apply final scale with per-car multiplier
        carMesh_->scale.set(uniformScale, uniformScale, uniformScale);
        carMesh_->scale.multiplyScalar(spec.scale);
        carMesh_->position.y = 0.3f;

        int overridden = 0;
        carMesh_->traverse([&](threepp::Object3D& obj) {
            if (auto mesh = dynamic_cast<threepp::Mesh*>(&obj)) {
                if (mesh->geometry()->getAttribute("normal") == nullptr) {
                    mesh->geometry()->computeVertexNormals();
                }
                // Preserve OBJ/MTL materials; only assign a basic one if missing
                if (!mesh->material()) {
                    auto mat = threepp::MeshPhongMaterial::create();
                    mat->color = spec.color;
                    mat->specular = threepp::Color::white;
                    mat->shininess = 120;
                    mesh->material() = mat;
                    overridden++;
                }
                mesh->castShadow = true; mesh->receiveShadow = true;
            }
        });
        if (overridden > 0) {
            std::cout << "[Car] Applied default material to " << overridden << " submesh(es) due to missing MTL/material." << std::endl;
        }
        scene_->add(carMesh_);
        std::cout << "[Car] OBJ loaded and added to scene." << std::endl;
    } catch (const std::exception& e) {
        std::cout << "[Car] OBJ load failed: " << e.what() << ", using fallback box." << std::endl;
        // Fallback simple car geometry
        auto carMat = MeshPhongMaterial::create(); carMat->color = spec.color; carMat->shininess = 80;
        auto carGeo = BoxGeometry::create(1.5, 0.6, 2.8);
        auto fallbackMesh = Mesh::create(carGeo, carMat);
        fallbackMesh->position.y = 0.3f;
        carMesh_ = std::make_shared<Group>(); carMesh_->add(fallbackMesh);
        carMesh_->scale.set(spec.scale, spec.scale, spec.scale);
        scene_->add(carMesh_);
    }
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

        // Playing: Integrate car physics from input
        // Save previous position for collision rollback
        prevX_ = car_.x; prevZ_ = car_.z;
        car_.update(input_, dt);
        carMesh_->position.set(car_.x, 0.3f, car_.z);
        carMesh_->rotation.y = car_.yaw;

        // Update camera controller after motion
        if (cameraController_) cameraController_->update(dt);

        // Stream terrain around the car's current position each frame
        if (streamer_) streamer_->update(carMesh_->position);

        // Refresh collision index and test simple sphere collision against obstacles
        if (collision_) {
            collision_->updateIndex();
            const Vector3 carCenter = carMesh_->position;
            if (collision_->testSphereCollision(carCenter, carColliderRadius_)) {
                // Collision: rollback position and halt
                car_.x = prevX_; car_.z = prevZ_; car_.speed = 0.f;
                carMesh_->position.set(car_.x, 0.3f, car_.z);
            }
        }

        if (sky_) sky_->update(camera_);
        renderer_.render(*scene_, *camera_);
    });
}
