//Dynamic Lights system

#include "scene/Lights.hpp"

using namespace threepp;

// Sun position offset relative to car (diagonal from above-right)
namespace { const Vector3 kSunOffset(40.f, 80.f, 40.f); }

std::shared_ptr<Group> createLights() {
    auto g = Group::create();

    // Ambient light for base illumination
    auto ambient = AmbientLight::create(Color::white, 0.5f);
    g->add(ambient);

    // Directional light (sun) with shadow casting
    auto sun = DirectionalLight::create(Color::white, 1.0f);
    sun->position.set(kSunOffset.x, kSunOffset.y, kSunOffset.z); // initial (car assumed at origin)
    sun->castShadow = true;

    if (sun->shadow && sun->shadow->camera) {
        if (auto* ortho = dynamic_cast<OrthographicCamera*>(sun->shadow->camera.get())) {
            // Shadow frustum sized to cover several terrain chunks around car
            ortho->left = -70.f; ortho->right = 70.f;
            ortho->top = 90.f;  ortho->bottom = -30.f;
            sun->shadow->mapSize.set(1536, 1536);  // High-res shadow map
            sun->shadow->bias = -0.0002f;          // Prevent shadow acne
            ortho->updateProjectionMatrix();
        }
    }

    sun->lookAt(Vector3(0,0,0));
    g->add(sun);
    return g;
}

/**
 * Update sun position to follow the car.
 * Called every frame with current car position.
 *
 * This ensures shadows render correctly even when car is far from world origin.
 */
void updateSunLight(std::shared_ptr<Group>& lights, const Vector3& carPos) {
    if (!lights) return;

    // Find directional light in group
    DirectionalLight* sun = nullptr;
    for (auto* child : lights->children) {
        sun = dynamic_cast<DirectionalLight*>(child);
        if (sun) break;
    }
    if (!sun) return;

    // Move light with car maintaining diagonal offset
    sun->position.set(carPos.x + kSunOffset.x, carPos.y + kSunOffset.y, carPos.z + kSunOffset.z);

    // Update target object (what the light points at) to match car
    Object3D* targetObj = nullptr;
    for (auto* child : lights->children) if (child->name == "SUN_TARGET") { targetObj = child; break; }
    if (!targetObj) {
        auto helper = Object3D::create();
        helper->name = "SUN_TARGET";
        helper->position.copy(carPos);
        lights->add(helper);
        targetObj = helper.get();
    }
    targetObj->position.copy(carPos);
    sun->setTarget(*targetObj);  // Directional light points at this target
    sun->lookAt(targetObj->position);
}
