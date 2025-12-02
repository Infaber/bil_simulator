#include "game/PowerupManager.hpp"
#include <threepp/loaders/OBJLoader.hpp>
#include <threepp/objects/Group.hpp>
#include <cmath>

using namespace threepp;

#ifndef PROJECT_SOURCE_DIR
#define PROJECT_SOURCE_DIR ""
#endif

PowerupManager::PowerupManager(Scene& scene, const PowerupConfig& config)
    : scene_(scene), config_(config), rng_(std::random_device{}()) {}

namespace {
    // Load OBJ model and scale uniformly
    std::shared_ptr<Object3D> loadObjScaled(const std::string& rel, float s) {
        try { OBJLoader l; auto root = l.load(std::string(PROJECT_SOURCE_DIR)+rel); if (root){ root->scale.set(s,s,s); for(auto* c: root->children){ c->castShadow=false; c->receiveShadow=false; } return root; } } catch(...){} return {}; }

    // Assign visual color based on powerup type (gold=shield, orange=nitro, white=default)
    Color powerupColor(PowerupType type){ switch(type){ case PowerupType::Shield: return {1.f,0.8f,0.f}; case PowerupType::Nitro: return {1.f,0.3f,0.f}; default: return {1.f,1.f,1.f}; } }
}

// Create 3D mesh for powerup: loads custom OBJ models for rocket/jump, fallback to emissive box
std::shared_ptr<Object3D> PowerupManager::createPowerupMesh(PowerupType type) {
    if (type==PowerupType::SpeedBoost) if (auto r=loadObjScaled("/assets/powerups/rocket/rocket.obj",0.15f)) return r;
    if (type==PowerupType::Jump)       if (auto j=loadObjScaled("/assets/powerups/jump/jump.obj",0.15f))   return j;
    // Fallback: shiny glowing cube for shield/nitro
    auto geom = BoxGeometry::create(0.8f,0.8f,0.8f); auto mat = MeshPhongMaterial::create();
    mat->color = mat->emissive = powerupColor(type); mat->emissiveIntensity=0.5f; mat->shininess=100;
    auto m = Mesh::create(geom,mat); m->castShadow=false; m->receiveShadow=false; return m;
}

Color PowerupManager::getPowerupColor(PowerupType type) const { return powerupColor(type); }

// Spawn a powerup at specific world position with floating animation
void PowerupManager::spawnPowerup(PowerupType type, const Vector3& pos) {
    PowerupItem it{type,pos,createPowerupMesh(type),3.f,0.6f,2.5f,pos.y,0.f,false}; if(!it.mesh) return; it.mesh->position.copy(pos); scene_.add(it.mesh); powerups_.push_back(it);
}

// Spawn random powerup type at given Z coordinates
void PowerupManager::spawnRandomPowerup(float z, float roadCenterX) {
    std::uniform_int_distribution<int> t(0,3); std::uniform_real_distribution<float> side(-3.f,3.f);
    spawnPowerup(static_cast<PowerupType>(t(rng_)), Vector3(roadCenterX+side(rng_),1.5f,z));
}

/**
 * Update all powerup animations and check for player collection.
 * - Animates rotation and bobbing (floating up/down) for uncollected powerups
 * - Positions held powerup behind car with gentle bob animation
 * - Checks collision with car and decrements active powerup timer
 */
void PowerupManager::update(const Vector3& carPos, float carYaw, float dt) {
    // Animate all uncollected powerups in the world
    for(auto& p: powerups_){ if(p.collected || !p.mesh) continue; p.mesh->rotation.y += p.rotationSpeed*dt; p.animTime += dt; p.mesh->position.y = p.initialY + std::sin(p.animTime*p.bobSpeed)*p.bobHeight; }

    // Update held powerup position (follows behind car)
    if (heldPowerupMesh_ && heldPowerup_){ heldPowerupBobTime_+=dt; const float behind=-5.f, up=3.f, bx = std::sin(carYaw)*behind, bz = std::cos(carYaw)*behind; heldPowerupMesh_->position.set(carPos.x+bx, carPos.y+up+ std::sin(heldPowerupBobTime_*4.f)*0.2f, carPos.z+bz); heldPowerupMesh_->rotation.y += dt*4.f; }

    checkCollision(carPos);

    // Countdown active powerup timer (e.g., shield duration, speed boost duration)
    if (activePowerup_){ activePowerup_->remainingTime -= dt; if (activePowerup_->remainingTime <= 0.f) activePowerup_.reset(); }
}

// Check if car is within collection radius (2 units) of any powerup
void PowerupManager::checkCollision(const Vector3& carPos) {
    constexpr float R=2.f, R2=R*R; for(size_t i=0;i<powerups_.size();++i){ auto& p=powerups_[i]; if(p.collected) continue; Vector3 d = carPos - p.position; d.y=0; if(d.x*d.x + d.z*d.z < R2){ collectPowerup(i); break; } }
}

/**
 * Collect a powerup and store it as "held" (player inventory).
 * Replaces any previously held powerup (can only hold one at a time).
 * Creates a smaller visual copy that follows behind the car.
 */
void PowerupManager::collectPowerup(size_t idx) {
    if(idx>=powerups_.size()) return; auto& p=powerups_[idx]; p.collected=true; if(p.mesh) p.mesh->removeFromParent(); if(heldPowerupMesh_){ heldPowerupMesh_->removeFromParent(); heldPowerupMesh_.reset(); }
    heldPowerup_ = HeldPowerup{p.type,false,0.f,0.f}; heldPowerupMesh_ = createPowerupMesh(p.type); if(heldPowerupMesh_){ if(p.type==PowerupType::SpeedBoost || p.type==PowerupType::Jump) heldPowerupMesh_->scale.multiplyScalar(0.5f); else heldPowerupMesh_->scale.set(0.5f,0.5f,0.5f); scene_.add(heldPowerupMesh_); }
}

// Activate held powerup (triggered by spacebar press in InputHandler)
bool PowerupManager::activateHeldPowerup() {
    if(!heldPowerup_) return false; startPowerupEffect(heldPowerup_->type); heldPowerup_.reset(); if(heldPowerupMesh_){ heldPowerupMesh_->removeFromParent(); heldPowerupMesh_.reset(); } return true;
}

// Start powerup effect with configured duration (shield=5s, speedboost=3s, jump=instant, nitro=2s)
void PowerupManager::startPowerupEffect(PowerupType type) {
    float dur=0.f; switch(type){ case PowerupType::SpeedBoost: dur=config_.speedBoostDuration; break; case PowerupType::Shield: dur=config_.shieldDuration; break; case PowerupType::Jump: dur=0.1f; break; case PowerupType::Nitro: dur=config_.nitroDuration; break; }
    activePowerup_ = HeldPowerup{type,true,dur,dur};
}

// Query functions for active powerup effects (used by PhysicsWorld and HUD)
bool PowerupManager::hasActivePowerup() const { return activePowerup_ && activePowerup_->remainingTime>0.f; }
std::optional<HeldPowerup> PowerupManager::getActivePowerup() const { return activePowerup_; }
std::optional<PowerupType> PowerupManager::getHeldPowerupType() const { return heldPowerup_? std::optional<PowerupType>(heldPowerup_->type): std::nullopt; }

// Speed multiplier for SpeedBoost powerup (e.g., 2x speed)
float PowerupManager::getSpeedMultiplier() const { return (activePowerup_ && activePowerup_->type==PowerupType::SpeedBoost && activePowerup_->remainingTime>0.f)? config_.speedBoostMultiplier:1.f; }

// Constant forward force for Nitro powerup (rocket boost)
float PowerupManager::getNitroForce() const { return (activePowerup_ && activePowerup_->type==PowerupType::Nitro && activePowerup_->remainingTime>0.f)? config_.nitroForce:0.f; }

// Shield blocks collision damage when active
bool PowerupManager::isShieldActive() const { return activePowerup_ && activePowerup_->type==PowerupType::Shield && activePowerup_->remainingTime>0.f; }

// Reset all powerups (called when restarting game)
void PowerupManager::reset() {
    for (auto& p : powerups_) if (p.mesh) p.mesh->removeFromParent();
    powerups_.clear();
    if (heldPowerupMesh_) { heldPowerupMesh_->removeFromParent(); heldPowerupMesh_.reset(); }
    heldPowerup_.reset();
    activePowerup_.reset();
    heldPowerupBobTime_ = 0.f;
}
