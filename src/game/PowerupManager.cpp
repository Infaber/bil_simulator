#include "game/PowerupManager.hpp"
#include <threepp/loaders/OBJLoader.hpp>
#include <threepp/objects/Group.hpp>

using namespace threepp;

#ifndef PROJECT_SOURCE_DIR
#define PROJECT_SOURCE_DIR ""
#endif

PowerupManager::PowerupManager(Scene& scene, const PowerupConfig& config)
    : scene_(scene), config_(config), rng_(std::random_device{}()) {}

namespace {
    std::shared_ptr<Object3D> loadObjScaled(const std::string& rel, float s) {
        try { OBJLoader l; auto root = l.load(std::string(PROJECT_SOURCE_DIR)+rel); if (root){ root->scale.set(s,s,s); for(auto* c: root->children){ c->castShadow=false; c->receiveShadow=false; } return root; } } catch(...){} return {}; }
    Color powerupColor(PowerupType type){ switch(type){ case PowerupType::Shield: return {1.f,0.8f,0.f}; case PowerupType::Nitro: return {1.f,0.3f,0.f}; default: return {1.f,1.f,1.f}; } }
}

std::shared_ptr<Object3D> PowerupManager::createPowerupMesh(PowerupType type) {
    if (type==PowerupType::SpeedBoost) if (auto r=loadObjScaled("/assets/powerups/rocket/rocket.obj",0.15f)) return r;
    if (type==PowerupType::Jump)       if (auto j=loadObjScaled("/assets/powerups/jump/jump.obj",0.15f))   return j;
    auto geom = BoxGeometry::create(0.8f,0.8f,0.8f); auto mat = MeshPhongMaterial::create();
    mat->color = mat->emissive = powerupColor(type); mat->emissiveIntensity=0.5f; mat->shininess=100;
    auto m = Mesh::create(geom,mat); m->castShadow=false; m->receiveShadow=false; return m;
}

Color PowerupManager::getPowerupColor(PowerupType type) const { return powerupColor(type); }

void PowerupManager::spawnPowerup(PowerupType type, const Vector3& pos) {
    PowerupItem it{type,pos,createPowerupMesh(type),3.f,0.6f,2.5f,pos.y,0.f,false}; if(!it.mesh) return; it.mesh->position.copy(pos); scene_.add(it.mesh); powerups_.push_back(it);
}

void PowerupManager::spawnRandomPowerup(float z, float roadCenterX) {
    std::uniform_int_distribution<int> t(0,3); std::uniform_real_distribution<float> side(-3.f,3.f);
    spawnPowerup(static_cast<PowerupType>(t(rng_)), Vector3(roadCenterX+side(rng_),1.5f,z));
}

void PowerupManager::update(const Vector3& carPos, float carYaw, float dt) {
    for(auto& p: powerups_){ if(p.collected || !p.mesh) continue; p.mesh->rotation.y += p.rotationSpeed*dt; p.animTime += dt; p.mesh->position.y = p.initialY + std::sin(p.animTime*p.bobSpeed)*p.bobHeight; }
    if (heldPowerupMesh_ && heldPowerup_){ heldPowerupBobTime_+=dt; const float behind=-5.f, up=3.f, bx = std::sin(carYaw)*behind, bz = std::cos(carYaw)*behind; heldPowerupMesh_->position.set(carPos.x+bx, carPos.y+up+ std::sin(heldPowerupBobTime_*4.f)*0.2f, carPos.z+bz); heldPowerupMesh_->rotation.y += dt*4.f; }
    checkCollision(carPos);
    if (activePowerup_){ activePowerup_->remainingTime -= dt; if (activePowerup_->remainingTime <= 0.f) activePowerup_.reset(); }
}

void PowerupManager::checkCollision(const Vector3& carPos) {
    constexpr float R=2.f, R2=R*R; for(size_t i=0;i<powerups_.size();++i){ auto& p=powerups_[i]; if(p.collected) continue; Vector3 d = carPos - p.position; d.y=0; if(d.x*d.x + d.z*d.z < R2){ collectPowerup(i); break; } }
}

void PowerupManager::collectPowerup(size_t idx) {
    if(idx>=powerups_.size()) return; auto& p=powerups_[idx]; p.collected=true; if(p.mesh) p.mesh->removeFromParent(); if(heldPowerupMesh_){ heldPowerupMesh_->removeFromParent(); heldPowerupMesh_.reset(); }
    heldPowerup_ = HeldPowerup{p.type,false,0.f,0.f}; heldPowerupMesh_ = createPowerupMesh(p.type); if(heldPowerupMesh_){ if(p.type==PowerupType::SpeedBoost || p.type==PowerupType::Jump) heldPowerupMesh_->scale.multiplyScalar(0.5f); else heldPowerupMesh_->scale.set(0.5f,0.5f,0.5f); scene_.add(heldPowerupMesh_); }
}

bool PowerupManager::activateHeldPowerup() {
    if(!heldPowerup_) return false; startPowerupEffect(heldPowerup_->type); heldPowerup_.reset(); if(heldPowerupMesh_){ heldPowerupMesh_->removeFromParent(); heldPowerupMesh_.reset(); } return true;
}

void PowerupManager::startPowerupEffect(PowerupType type) {
    float dur=0.f; switch(type){ case PowerupType::SpeedBoost: dur=config_.speedBoostDuration; break; case PowerupType::Shield: dur=config_.shieldDuration; break; case PowerupType::Jump: dur=0.1f; break; case PowerupType::Nitro: dur=config_.nitroDuration; break; }
    activePowerup_ = HeldPowerup{type,true,dur,dur};
}

bool PowerupManager::hasActivePowerup() const { return activePowerup_ && activePowerup_->remainingTime>0.f; }
std::optional<HeldPowerup> PowerupManager::getActivePowerup() const { return activePowerup_; }
std::optional<PowerupType> PowerupManager::getHeldPowerupType() const { return heldPowerup_? std::optional<PowerupType>(heldPowerup_->type): std::nullopt; }
float PowerupManager::getSpeedMultiplier() const { return (activePowerup_ && activePowerup_->type==PowerupType::SpeedBoost && activePowerup_->remainingTime>0.f)? config_.speedBoostMultiplier:1.f; }
float PowerupManager::getNitroForce() const { return (activePowerup_ && activePowerup_->type==PowerupType::Nitro && activePowerup_->remainingTime>0.f)? config_.nitroForce:0.f; }
bool PowerupManager::isShieldActive() const { return activePowerup_ && activePowerup_->type==PowerupType::Shield && activePowerup_->remainingTime>0.f; }

void PowerupManager::reset() {
    for (auto& p : powerups_) if (p.mesh) p.mesh->removeFromParent();
    powerups_.clear();
    if (heldPowerupMesh_) { heldPowerupMesh_->removeFromParent(); heldPowerupMesh_.reset(); }
    heldPowerup_.reset();
    activePowerup_.reset();
    heldPowerupBobTime_ = 0.f;
}
