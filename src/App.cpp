#include "App.hpp"
#include "threepp/loaders/OBJLoader.hpp"
#include <iostream>

using namespace threepp;

App::App()
    : canvas_("Bilsimulator", {{"aa", 4}}),
      renderer_(canvas_.size()),
      scene_(Scene::create()),
      camera_(PerspectiveCamera::create(60, canvas_.aspect(), 0.1, 100)) {

    setupScene();

    // Registrer tastelytter
    canvas_.addKeyListener(*this);
}

void App::onKeyPressed(KeyEvent event) {
    switch (event.key) {
        case Key::W: input_.forward = true; break;
        case Key::S: input_.backward = true; break;
        case Key::A: input_.left = true; break;
        case Key::D: input_.right = true; break;
        case Key::R: car_.reset(); break;
        default: break;
    }
}

void App::onKeyReleased(KeyEvent event) {
    switch (event.key) {
        case Key::W: input_.forward = false; break;
        case Key::S: input_.backward = false; break;
        case Key::A: input_.left = false; break;
        case Key::D: input_.right = false; break;
        default: break;
    }
}

void App::setupScene() {
    // Bakgrunn
    scene_->background = Color::skyblue;

    // Lys
    auto light = AmbientLight::create(Color::white, 0.9f);
    scene_->add(light);

    // Bakke
    auto groundMat = MeshPhongMaterial::create();
    groundMat->color = Color::darkgreen;
    auto ground = Mesh::create(PlaneGeometry::create(200, 200), groundMat);
    ground->rotation.x = -math::PI / 2;
    scene_->add(ground);

    // --- Last inn bilmodell (OBJ) ---
    try {
        threepp::OBJLoader loader;
        carMesh_ = loader.load("assets/LamboAvent.obj"); // filsti
        carMesh_->scale.set(0.4f, 0.4f, 0.4f);
        carMesh_->position.y = 0.3f;
        scene_->add(carMesh_);
        std::cout << "Bilmodell lastet!" << std::endl;
    } catch (const std::exception& e) {
        std::cerr << "Kunne ikke laste bilmodell: " << e.what() << std::endl;

        // fallback – rød boks
        auto carMat = MeshPhongMaterial::create();
        carMat->color = Color::red;
        auto carGeo = BoxGeometry::create(1.5, 0.6, 2.8);
        auto fallbackMesh = Mesh::create(carGeo, carMat);
        fallbackMesh->position.y = 0.3f;

        // Pakk inn i en gruppe slik at typer passer
        carMesh_ = std::make_shared<Group>();
        carMesh_->add(fallbackMesh);

        scene_->add(carMesh_);

    }

    // Kamera
    camera_->position.set(0, 5, 10);
    camera_->lookAt(carMesh_->position);
}

void App::run() {
    Clock clock;

    canvas_.animate([&] {
        float dt = clock.getDelta();

        // Oppdater bilens bevegelse
        car_.update(input_, dt);
        carMesh_->position.set(car_.x, 0.3f, car_.z);
        carMesh_->rotation.y = car_.yaw;

        // Følg bilen med kamera
        Vector3 camPos = carMesh_->position + Vector3(std::sin(car_.yaw) * -10, 5, std::cos(car_.yaw) * -10);
        camera_->position.lerp(camPos, 3 * dt);
        camera_->lookAt(carMesh_->position);

        renderer_.render(*scene_, *camera_);
    });
}
