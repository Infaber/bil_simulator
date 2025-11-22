#include "scene/Lights.hpp"

using namespace threepp;

// Single moving sun offset relative to car to keep ground & road lit uniformly
namespace { const Vector3 kSunOffset(40.f, 80.f, 40.f); }

std::shared_ptr<Group> createLights() {
    auto g = Group::create();

    auto ambient = AmbientLight::create(Color::white, 0.5f);
    g->add(ambient);

    auto sun = DirectionalLight::create(Color::white, 1.0f);
    sun->position.set(kSunOffset.x, kSunOffset.y, kSunOffset.z); // initial (car assumed at origin)
    sun->castShadow = true;

    if (sun->shadow && sun->shadow->camera) {
        if (auto* ortho = dynamic_cast<OrthographicCamera*>(sun->shadow->camera.get())) {
            // Frustum sized to keep nearby streamed chunks lit & shadowed
            ortho->left = -70.f; ortho->right = 70.f;
            ortho->top = 90.f;  ortho->bottom = -30.f;
            sun->shadow->mapSize.set(1536, 1536);
            sun->shadow->bias = -0.0002f;
            ortho->updateProjectionMatrix();
        }
    }

    sun->lookAt(Vector3(0,0,0));
    g->add(sun);
    return g;
}

void updateSunLight(std::shared_ptr<Group>& lights, const Vector3& carPos) {
    if (!lights) return;
    DirectionalLight* sun = nullptr;
    for (auto* child : lights->children) {
        sun = dynamic_cast<DirectionalLight*>(child);
        if (sun) break;
    }
    if (!sun) return;

    // Move light with car maintaining diagonal offset
    sun->position.set(carPos.x + kSunOffset.x, carPos.y + kSunOffset.y, carPos.z + kSunOffset.z);

    // Update target (using helper object) to match car for consistent direction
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
    sun->setTarget(*targetObj);
    sun->lookAt(targetObj->position);

    // Increase shadow quality near vehicle: tighter frustum & higher resolution
    if (sun->shadow && sun->shadow->camera) {
        if (auto* ortho = dynamic_cast<OrthographicCamera*>(sun->shadow->camera.get())) {
            // Tighter bounds for denser shadow texels (focus around car)
            ortho->left = -50.f; ortho->right = 50.f;
            ortho->top = 70.f;  ortho->bottom = -20.f;
            // High-res shadow map (consider lowering if performance drops)
            sun->shadow->mapSize.set(4096, 4096);
            // Bias tuning: reduce shadow acne without floating
            sun->shadow->bias = -0.0001f;
            // Normal bias to push shadow receiver slightly along normal for sharper contact without acne
            sun->shadow->normalBias = 0.5f;
            // Radius for slight softening (PCF kernel)
            sun->shadow->radius = 2.f;
            ortho->updateProjectionMatrix();
        }
    }
}
