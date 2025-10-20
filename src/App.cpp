#include "App.hpp"
#include "threepp/loaders/OBJLoader.hpp"
#include "scene/Lights.hpp"
#include "scene/CameraController.hpp"
#include "InputHandler.hpp"
#include "scene/TerrainStreamer.hpp"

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

    inputHandler_->onForward  = [this](bool v) { input_.forward  = v; };
    inputHandler_->onBackward = [this](bool v) { input_.backward = v; };
    inputHandler_->onLeft     = [this](bool v) { input_.left     = v; };
    inputHandler_->onRight    = [this](bool v) { input_.right    = v; };
    inputHandler_->onReset    = [this]()      { car_.reset();        };
}

App::~App() = default;

void App::setupScene() {
    // set background once
    scene_->background = Color::skyblue;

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

    // Lights
    auto lights = createLights();
    scene_->add(lights);

    try {
        threepp::OBJLoader loader;
        carMesh_ = loader.load("assets/lambo.obj");
        carMesh_->scale.set(0.01f, 0.01f, 0.01f);
        carMesh_->scale.multiplyScalar(1.225f);
        carMesh_->position.y = 0.3f;

        carMesh_->traverse([](threepp::Object3D& obj) {
            if (auto mesh = dynamic_cast<threepp::Mesh*>(&obj)) {
                if (mesh->geometry()->getAttribute("normal") == nullptr) {
                    mesh->geometry()->computeVertexNormals();
                }
                auto mat = threepp::MeshPhongMaterial::create();
                mat->color = threepp::Color(0.8f, 0.1f, 0.1f);
                mat->specular = threepp::Color::white;
                mat->shininess = 120;
                mesh->material() = mat;
                mesh->castShadow = true; mesh->receiveShadow = true;
            }
        });
        scene_->add(carMesh_);
    } catch (const std::exception&) {
        // Fallback simple car geometry if model load fails
        auto carMat = MeshPhongMaterial::create(); carMat->color = Color::red; carMat->shininess = 80;
        auto carGeo = BoxGeometry::create(1.5, 0.6, 2.8);
        auto fallbackMesh = Mesh::create(carGeo, carMat);
        fallbackMesh->position.y = 0.3f;
        carMesh_ = std::make_shared<Group>(); carMesh_->add(fallbackMesh);
        carMesh_->scale.set(1.225f, 1.225f, 1.225f);
        scene_->add(carMesh_);
    }

    // Camera follows car via CameraController
    camera_->position.set(0, 7, 18);
    camera_->lookAt(carMesh_->position);
    cameraController_ = std::make_unique<CameraController>(camera_, carMesh_, 18.f, 6.5f, 3.f);
}

void App::run() {
    Clock clock;
    canvas_.animate([&] {
        float dt = clock.getDelta();

        // Integrate car physics from input
        car_.update(input_, dt);
        carMesh_->position.set(car_.x, 0.3f, car_.z);
        carMesh_->rotation.y = car_.yaw;

        if (cameraController_) cameraController_->update(dt);

        // Stream terrain around the car's current position each frame
        if (streamer_) streamer_->update(carMesh_->position);

        renderer_.render(*scene_, *camera_);
    });
}
