#include "scene/Lights.hpp"
#include <threepp/threepp.hpp>

using namespace threepp;

std::shared_ptr<Group> createLights() {
    auto group = Group::create();

    // Ambient light
    auto ambient = AmbientLight::create(0xffffff, 0.4f);
    group->add(ambient);

    // Directional light (sun)
    auto sun = DirectionalLight::create(0xfff5e6, 1.2f);
    sun->position.set(50, 100, 50);
    sun->castShadow = true;
    sun->shadow->mapSize.set(4096, 4096);

    // Configure shadow camera
    if (auto shadowCam = sun->shadow->camera->as<OrthographicCamera>()) {
        shadowCam->left = -60;
        shadowCam->right = 60;
        shadowCam->top = 60;
        shadowCam->bottom = -60;
        shadowCam->nearPlane = 10;
        shadowCam->farPlane = 300;
        shadowCam->updateProjectionMatrix();
    }
    sun->shadow->bias = -0.0005f;

    group->add(sun);

    return group;
}

void updateSunLight(std::shared_ptr<Group>& lights, const Vector3& carPos) {
    if (!lights) return;

    // Find and update directional light
    for (auto& child : lights->children) {
        if (auto dirLight = child->as<DirectionalLight>()) {
            // Update light position to follow car
            dirLight->position.set(carPos.x + 50, 100, carPos.z + 50);
            dirLight->lookAt(carPos);

            // Update shadow camera
            if (auto shadowCam = dirLight->shadow->camera->as<OrthographicCamera>()) {
                shadowCam->position.copy(dirLight->position);
                shadowCam->lookAt(carPos);
                shadowCam->updateMatrixWorld();
            }
            break;
        }
    }
}

