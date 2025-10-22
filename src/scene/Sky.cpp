#include "scene/Sky.hpp"
#include <threepp/threepp.hpp>
#include "threepp/loaders/TextureLoader.hpp"

using namespace threepp;

Sky::Sky(std::shared_ptr<threepp::Scene> scene) : scene_(std::move(scene)) {}
Sky::~Sky() = default;

void Sky::init(const std::string& texturePath) {
    // Geometry: big sphere
    const float radius = 1000.f;
    auto geo = SphereGeometry::create(radius, 32, 18);

    // Material
    auto mat = MeshBasicMaterial::create();
    mat->depthWrite = false; // don't write to depth buffer
    mat->depthTest = true;   // respect depth so scene objects can draw over it
    mat->fog = false;        // not affected by scene fog
    mat->side = Side::Back;  // render inside faces

    // Try load texture
    try {
        TextureLoader tl;
        auto tex = tl.load(texturePath, /*flipY*/ false);
        if (tex) {
            mat->map = tex;
        } else {
            mat->color = Color::skyblue;
        }
    } catch (...) {
        mat->color = Color::skyblue;
    }

    dome_ = Mesh::create(geo, mat);
    dome_->name = "SkyDome";
    dome_->frustumCulled = false; // always draw
    dome_->matrixAutoUpdate = true;

    if (scene_) scene_->add(dome_);
}

void Sky::update(const std::shared_ptr<threepp::Camera>& camera) {
    if (!dome_ || !camera) return;
    // Follow camera position
    dome_->position.copy(camera->position);
}

void Sky::setVisible(bool v) {
    if (dome_) dome_->visible = v;
}
