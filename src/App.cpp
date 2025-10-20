#include "App.hpp"
#include "threepp/loaders/OBJLoader.hpp"
#include "scene/Lights.hpp"
#include "scene/Environment.hpp"
#include "scene/CameraController.hpp"
#include "InputHandler.hpp"
#include <iostream>

using namespace threepp;

App::App()
    : canvas_("Bilsimulator", {{"aa", 4}}),
      renderer_(canvas_.size()),
      scene_(Scene::create()),
      camera_(PerspectiveCamera::create(60, canvas_.aspect(), 0.1, 100)) {

    renderer_.shadowMap().enabled = true; // Aktiverer skygge

    setupScene();

    // Registrer tastelytter via InputHandler og koble callbacks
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
    // Miljø (bakgrunn, bakken, veier, bygg, trær)
    EnvironmentConfig cfg;
    cfg.groundSize = 600.f;
    cfg.gridCount = 5;              // flere veier og celler
    cfg.roadWidth = 14.f;
    cfg.minBuildingsPerCell = 2;    // mer bebyggelse per celle
    cfg.maxBuildingsPerCell = 6;
    cfg.treeCount = 350;            // flere trær
    cfg.seed = 42;                  // stabil layout; sett 0 for tilfeldig

    applyEnvironment(*scene_, cfg);

    // Lys
    auto lights = createLights();
    scene_->add(lights);

    try {
        threepp::OBJLoader loader;
        carMesh_ = loader.load("assets/lambo.obj");

        carMesh_->scale.set(0.01f, 0.01f, 0.01f);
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

                mesh->castShadow = true;
                mesh->receiveShadow = true;
            }
        });

        scene_->add(carMesh_);
        std::cout << "Bilmodell lastet!" << std::endl;

    } catch (const std::exception& e) {
        std::cerr << "Kunne ikke laste bilmodell: " << e.what() << std::endl;

        auto carMat = MeshPhongMaterial::create();
        carMat->color = Color::red;
        carMat->shininess = 80;
        auto carGeo = BoxGeometry::create(1.5, 0.6, 2.8);
        auto fallbackMesh = Mesh::create(carGeo, carMat);
        fallbackMesh->position.y = 0.3f;

        carMesh_ = std::make_shared<Group>();
        carMesh_->add(fallbackMesh);
        scene_->add(carMesh_);
    }

    // Sett initialt kamera og lag controller
    camera_->position.set(0, 5, 10);
    camera_->lookAt(carMesh_->position);
    cameraController_ = std::make_unique<CameraController>(camera_, carMesh_, 10.f, 5.f, 3.f);
}

void App::run() {
    Clock clock;

    canvas_.animate([&] {
        float dt = clock.getDelta();

        // Oppdater bilens bevegelse
        car_.update(input_, dt);
        carMesh_->position.set(car_.x, 0.3f, car_.z);
        carMesh_->rotation.y = car_.yaw;

        // Kamera følger bilen
        if (cameraController_) cameraController_->update(dt);

        renderer_.render(*scene_, *camera_);
    });
}
