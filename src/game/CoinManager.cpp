#include "game/CoinManager.hpp"
#include <threepp/loaders/OBJLoader.hpp>
#include <threepp/materials/MeshPhongMaterial.hpp>
#include <threepp/geometries/CylinderGeometry.hpp>
#include <threepp/objects/Group.hpp>
#include <cmath>

using namespace threepp;

CoinManager::CoinManager(Scene& scene)
    : scene_(scene), rng_(std::random_device{}()) {}

std::shared_ptr<Object3D> CoinManager::loadCoinModel() {
#ifndef PROJECT_SOURCE_DIR
#define PROJECT_SOURCE_DIR ""
#endif
    try {
        OBJLoader loader;
        // Expect coin mesh at assets/coin/coin.obj
        auto root = loader.load(std::string(PROJECT_SOURCE_DIR) + "/assets/coin/coin.obj");
        if (root) {
            // Reasonable size for pickup
            root->scale.set(0.75f, 0.75f, 0.75f);
            for (auto* c : root->children) { c->castShadow = false; c->receiveShadow = false; }
            return root;
        }
    } catch (...) {
        // Fallback primitive if OBJ fails
    }

    // Fallback: thin cylinder disc colored gold
    auto geom = CylinderGeometry::create(0.4f, 0.4f, 0.1f, 24);
    auto mat = MeshPhongMaterial::create();
    mat->color.setRGB(1.0f, 0.84f, 0.0f);
    mat->emissive.setRGB(0.6f, 0.5f, 0.1f);
    mat->emissiveIntensity = 0.2f;
    auto mesh = Mesh::create(geom, mat);
    mesh->rotation.x = math::PI / 2; // face camera
    return mesh;
}

void CoinManager::spawnCoin(const Vector3& position) {
    CoinItem item;
    item.position = position;
    item.mesh = loadCoinModel();
    if (!item.mesh) return;
    item.mesh->position.copy(position);
    item.initialY = position.y;
    scene_.add(item.mesh);
    coins_.push_back(std::move(item));
}

void CoinManager::spawnRandomCoin(float roadZ, float roadCenterX) {
    std::uniform_real_distribution<float> xOffset(-3.0f, 3.0f);
    const float x = roadCenterX + xOffset(rng_);
    const float y = 1.2f; // hover above road
    const float z = roadZ;
    spawnCoin(Vector3(x, y, z));
}

void CoinManager::update(const Vector3& carPosition, float dt) {
    constexpr float collectRadius = 1.5f;

    for (auto& coin : coins_) {
        if (coin.collected || !coin.mesh) continue;

        // Spin and bob
        coin.animTime += dt;
        coin.mesh->rotation.y += 4.0f * dt;
        const float bob = std::sin(coin.animTime * 3.0f) * 0.25f;
        coin.mesh->position.y = coin.initialY + bob;

        // Proximity check (XZ-plane)
        Vector3 d = carPosition - coin.mesh->position;
        d.y = 0;
        if ((d.x * d.x + d.z * d.z) < collectRadius * collectRadius) {
            coin.collected = true;
            if (coin.mesh) coin.mesh->removeFromParent();
            coinCount_ += 1;
        }
    }
}
