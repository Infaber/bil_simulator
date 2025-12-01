#include "game/CoinManager.hpp"
#include <threepp/loaders/OBJLoader.hpp>
#include <threepp/materials/MeshPhongMaterial.hpp>
#include <threepp/geometries/CylinderGeometry.hpp>
#include <cmath>

using namespace threepp;

CoinManager::CoinManager(Scene& scene): scene_(scene), rng_(std::random_device{}()) {}

std::shared_ptr<Object3D> CoinManager::loadCoinModel() {
#ifndef PROJECT_SOURCE_DIR
#define PROJECT_SOURCE_DIR ""
#endif
    try {
        OBJLoader l;
        auto root = l.load(std::string(PROJECT_SOURCE_DIR)+"/assets/coin/coin.obj");
        if (root) {
            root->scale.set(0.75f,0.75f,0.75f);
            for(auto* c: root->children) c->castShadow=c->receiveShadow=false;
            return root;
        }
    } catch(...) {}
    // Fallback gold disc
    auto geom = CylinderGeometry::create(0.4f,0.4f,0.1f,24);
    auto mat = MeshPhongMaterial::create();
    mat->color = {1.f,0.84f,0.f};
    mat->emissive = {0.6f,0.5f,0.1f};
    mat->emissiveIntensity = 0.2f;
    auto mesh = Mesh::create(geom,mat);
    mesh->rotation.x = math::PI * 0.5f;
    return mesh;
}

void CoinManager::spawnCoin(const Vector3& pos) {
    CoinItem coin;
    coin.position = pos;
    coin.mesh = loadCoinModel();
    if(!coin.mesh) return;
    coin.mesh->position.copy(pos);
    coin.initialY = pos.y;
    scene_.add(coin.mesh);
    coins_.push_back(std::move(coin));
}

void CoinManager::spawnRandomCoin(float z, float roadCenterX) {
    std::uniform_real_distribution<float> off(-3.f,3.f);
    spawnCoin(Vector3(roadCenterX+off(rng_),1.2f,z));
}

void CoinManager::update(const Vector3& carPos, float dt) {
    constexpr float R=1.5f, R2=R*R;
    for(auto& c: coins_) {
        if(c.collected || !c.mesh) continue;
        c.animTime += dt;
        c.mesh->rotation.y += 4.f*dt;
        c.mesh->position.y = c.initialY + std::sin(c.animTime*3.f)*0.25f;
        Vector3 d = carPos - c.mesh->position; d.y=0.f;
        if(d.x*d.x + d.z*d.z < R2) {
            c.collected=true;
            if(c.mesh) c.mesh->removeFromParent();
            ++coinCount_;
        }
    }
}

void CoinManager::reset() {
    for (auto& c : coins_) if (c.mesh) c.mesh->removeFromParent();
    coins_.clear();
    coinCount_ = 0;
}
