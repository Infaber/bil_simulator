#include "App.hpp"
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
    // Bakgrunnsfarge
    scene_->background = threepp::Color::skyblue;

    // Lys
    auto light = threepp::AmbientLight::create(threepp::Color::white, 0.8f);
    scene_->add(light);

    // Plan (bakke)
    auto planeMat = threepp::MeshPhongMaterial::create();
    planeMat->color = threepp::Color::darkgreen;
    auto plane = threepp::Mesh::create(threepp::PlaneGeometry::create(200, 200), planeMat);
    plane->rotation.x = -threepp::math::PI / 2;
    scene_->add(plane);

    // Bil (enkelt geometrisk objekt)
    auto carMat = threepp::MeshPhongMaterial::create();
    carMat->color = threepp::Color::red;
    auto carGeo = threepp::BoxGeometry::create(1.5, 0.6, 2.8);
    carMesh_ = threepp::Mesh::create(carGeo, carMat);
    carMesh_->position.y = 0.3f;
    scene_->add(carMesh_);

    // Kamera
    camera_->position.set(0, 5, 10);
    camera_->lookAt(carMesh_->position);
}

void App::run() {
    threepp::Clock clock;
    canvas_.animate([&] {
        float dt = clock.getDelta();
        car_.update(input_, dt);
        carMesh_->position.set(car_.x, 0.3f, car_.z);
        carMesh_->rotation.y = car_.yaw;
        camera_->position.set(0, 5, 10);
        camera_->lookAt(carMesh_->position);
        renderer_.render(*scene_, *camera_);
    });
}
