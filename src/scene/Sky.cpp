#include "scene/Sky.hpp"
#include <threepp/threepp.hpp>
#include "threepp/loaders/TextureLoader.hpp"

using namespace threepp;

Sky::Sky(std::shared_ptr<threepp::Scene> scene)
    : scene_(std::move(scene)) {}

Sky::~Sky() = default;

void Sky::init(const std::string& texturePath) {
    // Create large sphere for sky dome
    constexpr float skyRadius = 1000.f;
    constexpr int horizontalSegments = 32;
    constexpr int verticalSegments = 18;
    auto geometry = SphereGeometry::create(skyRadius, horizontalSegments, verticalSegments);

    // Setup sky material
    auto material = MeshBasicMaterial::create();
    material->depthWrite = false; // Don't occlude other objects
    material->depthTest = true;   // Respect depth ordering
    material->fog = false;        // Ignore scene fog
    material->side = Side::Back;  // Render inside of sphere

    // Load sky texture
    try {
        TextureLoader textureLoader;
        auto texture = textureLoader.load(texturePath, false);

        if (texture) {
            material->map = texture;
        } else {
            // Fallback to solid color
            material->color = Color::skyblue;
        }
    } catch (...) {
        // Use fallback color on texture load failure
        material->color = Color::skyblue;
    }

    // Create sky dome mesh
    dome_ = Mesh::create(geometry, material);
    dome_->name = "SkyDome";
    dome_->frustumCulled = false; // Always visible
    dome_->matrixAutoUpdate = true;

    if (scene_) {
        scene_->add(dome_);
    }
}

void Sky::update(const std::shared_ptr<threepp::Camera>& camera) {
    if (!dome_ || !camera) return;

    // Keep sky centered on camera for infinite distance effect
    dome_->position.copy(camera->position);
}

void Sky::setVisible(const bool visible) {
    if (dome_) {
        dome_->visible = visible;
    }
}
