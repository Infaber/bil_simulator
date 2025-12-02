/**
 * Coin Collection System
 *
 * Manages spawning, animation, and collection of coins.
 * Coins float with bobbing animation and spin.
 * Win condition: collect 20 coins.
 */

#include "game/CoinManager.hpp"
#include <threepp/loaders/OBJLoader.hpp>
#include <threepp/materials/MeshPhongMaterial.hpp>
#include <threepp/geometries/CylinderGeometry.hpp>
#include <cmath>

using namespace threepp;

CoinManager::CoinManager(Scene& scene): scene_(scene), rng_(std::random_device{}()) {}

CoinManager::~CoinManager() {
    for (auto& c : coins_) if (c.mesh) c.mesh->removeFromParent();
}

std::shared_ptr<Object3D> CoinManager::loadCoinModel() {
#ifndef PROJECT_SOURCE_DIR
#define PROJECT_SOURCE_DIR ""
#endif
    // Try to load coin OBJ model
    const std::string coinPath = std::string(PROJECT_SOURCE_DIR)+"/assets/coin/coin.obj";
    try {
        OBJLoader l;
        auto root = l.load(coinPath);
        if (root) {
            root->scale.set(0.75f,0.75f,0.75f);
            for(auto* c: root->children) c->castShadow=c->receiveShadow=false;  // Performance: no shadows
            return root;
        }
    } catch(const std::exception& e) {
        // Silent fallback - coin model optional
    }

    // Fallback: simple gold disc if OBJ not found
    auto geom = CylinderGeometry::create(0.4f,0.4f,0.1f,24);
    auto mat = MeshPhongMaterial::create();
    mat->color = {1.f,0.84f,0.f};        // Gold color
    mat->emissive = {0.6f,0.5f,0.1f};
    mat->emissiveIntensity = 0.2f;
    auto mesh = Mesh::create(geom,mat);
    mesh->rotation.x = math::PI * 0.5f;  // Stand upright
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
    constexpr float R=1.5f, R2=R*R;  // Collection radius

    // Prune coins that lost their parent due to chunk unload, or are too far
    constexpr float maxKeepDist = 600.f; // keep within ~600 units
    coins_.erase(std::remove_if(coins_.begin(), coins_.end(), [&](CoinItem& c){
        if (c.collected) return true; // already collected -> remove entry if mesh removed
        if (!c.mesh || !c.mesh->parent) { if (c.mesh) c.mesh->removeFromParent(); return true; }
        Vector3 d = carPos - c.mesh->position; d.y=0.f; return (d.length() > maxKeepDist);
    }), coins_.end());

    for(auto& c: coins_) {
        if(c.collected || !c.mesh) continue;

        // Animate coin: spin and bob
        c.animTime += dt;
        c.mesh->rotation.y += 4.f*dt;  // Rotation speed
        c.mesh->position.y = c.initialY + std::sin(c.animTime*3.f)*0.25f;  // Vertical bob

        // Check 2D distance to car
        Vector3 d = carPos - c.mesh->position; d.y=0.f;
        if(d.x*d.x + d.z*d.z < R2) {  // Distance squared check
            c.collected=true;
            if(c.mesh) { c.mesh->removeFromParent(); c.mesh.reset(); }
            ++coinCount_;
        }
    }
}

void CoinManager::reset() {
    for (auto& c : coins_) if (c.mesh) c.mesh->removeFromParent();
    coins_.clear();
    coinCount_ = 0;
}
