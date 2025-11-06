#include "game/PowerupManager.hpp"
#include <threepp/loaders/OBJLoader.hpp>
#include <threepp/objects/Group.hpp>
#include <cmath>

using namespace threepp;

PowerupManager::PowerupManager(Scene& scene, const PowerupConfig& config)
    : scene_(scene), config_(config), rng_(std::random_device{}()) {}

std::shared_ptr<Object3D> PowerupManager::createPowerupMesh(PowerupType type) {
    // Special handling for SpeedBoost - load rocket model
    if (type == PowerupType::SpeedBoost) {
        try {
            OBJLoader loader;
            auto rocketRoot = loader.load(std::string(PROJECT_SOURCE_DIR) + "/assets/powerups/rocket/rocket.obj");

            if (rocketRoot) {
                // Make it smaller (previously 0.5)
                rocketRoot->scale.set(0.15f, 0.15f, 0.15f);

                // Disable shadows for all children to keep it lightweight
                for (auto* child : rocketRoot->children) {
                    child->castShadow = false;
                    child->receiveShadow = false;
                }

                return rocketRoot;
            }
        } catch (...) {
            // If loading fails, fall through to create a fallback cube
        }
    }

    // Special handling for Jump - load jump model
    if (type == PowerupType::Jump) {
        try {
            OBJLoader loader;
            auto jumpRoot = loader.load(std::string(PROJECT_SOURCE_DIR) + "/assets/powerups/jump/jump.obj");

            if (jumpRoot) {
                // Make it smaller
                jumpRoot->scale.set(0.15f, 0.15f, 0.15f);

                // Disable shadows for all children to keep it lightweight
                for (auto* child : jumpRoot->children) {
                    child->castShadow = false;
                    child->receiveShadow = false;
                }

                return jumpRoot;
            }
        } catch (...) {
            // If loading fails, fall through to create a fallback cube
        }
    }

    // Fallback: Create glowing cube for other powerups or if models fail to load
    auto geometry = BoxGeometry::create(0.8f, 0.8f, 0.8f);
    auto material = MeshPhongMaterial::create();

    material->color = getPowerupColor(type);
    material->emissive = getPowerupColor(type);
    material->emissiveIntensity = 0.5f;
    material->shininess = 100;

    auto mesh = Mesh::create(geometry, material); // Mesh is an Object3D
    mesh->castShadow = false; // Don't cast shadows for powerups
    mesh->receiveShadow = false;

    return mesh;
}

Color PowerupManager::getPowerupColor(PowerupType type) const {
    switch (type) {
        case PowerupType::Shield:
            return Color(1.0f, 0.8f, 0.0f); // Gold
        case PowerupType::Nitro:
            return Color(1.0f, 0.3f, 0.0f); // Orange-red
        default:
            return Color(1.0f, 1.0f, 1.0f); // White
    }
}

void PowerupManager::spawnPowerup(PowerupType type, const Vector3& position) {
    PowerupItem item;
    item.type = type;
    item.position = position;
    item.mesh = createPowerupMesh(type);
    item.mesh->position.copy(position);
    item.initialY = position.y;
    item.animTime = 0.0f;
    item.collected = false;

    scene_.add(item.mesh);
    powerups_.push_back(item);
}

void PowerupManager::spawnRandomPowerup(float roadZ, float roadCenterX) {
    // Random powerup type
    std::uniform_int_distribution<int> typeDist(0, 3);
    PowerupType type = static_cast<PowerupType>(typeDist(rng_));

    // Spawn slightly to the side of road center
    std::uniform_real_distribution<float> sideDist(-3.0f, 3.0f);
    float offsetX = sideDist(rng_);

    Vector3 position(roadCenterX + offsetX, 1.5f, roadZ);
    spawnPowerup(type, position);
}

void PowerupManager::update(const Vector3& carPosition, float carYaw, float dt) {
    // Animate powerups (rotation and bobbing)
    for (auto& powerup : powerups_) {
        if (powerup.collected || !powerup.mesh) continue;

        // Rotate around Y for visibility
        powerup.mesh->rotation.y += powerup.rotationSpeed * dt;

        // Bob up and down using per-item time
        powerup.animTime += dt;
        const float bobOffset = std::sin(powerup.animTime * powerup.bobSpeed) * powerup.bobHeight;
        powerup.mesh->position.y = powerup.initialY + bobOffset;
    }

    // Update held powerup visual (follows car)
    if (heldPowerupMesh_ && heldPowerup_.has_value()) {
        heldPowerupBobTime_ += dt;

        // Position behind and above the car (relative to car's orientation)
        const float offsetBehind = -5.0f;  // further behind car to keep apparent size similar
        const float offsetUp = 3.0f;       // slightly higher

        // Transform offset from car local to world space
        const float worldOffsetX = std::sin(carYaw) * offsetBehind;
        const float worldOffsetZ = std::cos(carYaw) * offsetBehind;

        // Calculate bob offset (smaller, faster)
        const float bobOffset = std::sin(heldPowerupBobTime_ * 4.0f) * 0.2f;

        heldPowerupMesh_->position.set(
            carPosition.x + worldOffsetX,
            carPosition.y + offsetUp + bobOffset,
            carPosition.z + worldOffsetZ
        );

        // Rotate for visual interest (spins while following)
        heldPowerupMesh_->rotation.y += dt * 4.0f;
    }

    // Check for collection
    checkCollision(carPosition);

    // Update active powerup timer
    if (activePowerup_.has_value()) {
        activePowerup_->remainingTime -= dt;

        if (activePowerup_->remainingTime <= 0.0f) {
            activePowerup_.reset();
        }
    }
}

void PowerupManager::checkCollision(const Vector3& carPosition) {
    constexpr float collectionRadius = 2.0f;

    for (size_t i = 0; i < powerups_.size(); ++i) {
        auto& powerup = powerups_[i];
        if (powerup.collected) continue;

        // Check distance
        Vector3 delta = carPosition - powerup.position;
        delta.y = 0; // Ignore height difference
        float distSq = delta.x * delta.x + delta.z * delta.z;

        if (distSq < collectionRadius * collectionRadius) {
            collectPowerup(i);
            break; // Only collect one per frame
        }
    }
}

void PowerupManager::collectPowerup(size_t index) {
    if (index >= powerups_.size()) return;

    auto& powerup = powerups_[index];
    powerup.collected = true;

    // Remove from scene
    if (powerup.mesh) {
        powerup.mesh->removeFromParent();
    }

    // Remove old held powerup visual if replacing
    if (heldPowerupMesh_) {
        heldPowerupMesh_->removeFromParent();
        heldPowerupMesh_.reset();
    }

    // Store as held powerup (replace existing if any)
    heldPowerup_ = HeldPowerup{powerup.type, false, 0.0f, 0.0f};

    // Create visual indicator (follows car). Keep model scale identical to spawned, but halve it when held
    heldPowerupMesh_ = createPowerupMesh(powerup.type);
    if (powerup.type == PowerupType::SpeedBoost || powerup.type == PowerupType::Jump) {
        // Halve model size relative to the OBJ's base scale
        heldPowerupMesh_->scale.multiplyScalar(0.5f);
    } else {
        // Only shrink other fallback visuals
        heldPowerupMesh_->scale.set(0.5f, 0.5f, 0.5f);
    }
    scene_.add(heldPowerupMesh_);
}

bool PowerupManager::activateHeldPowerup() {
    if (!heldPowerup_.has_value()) {
        return false;
    }

    startPowerupEffect(heldPowerup_->type);
    heldPowerup_.reset();

    // Remove held powerup visual
    if (heldPowerupMesh_) {
        heldPowerupMesh_->removeFromParent();
        heldPowerupMesh_.reset();
    }

    return true;
}

void PowerupManager::startPowerupEffect(PowerupType type) {
    HeldPowerup effect;
    effect.type = type;
    effect.active = true;

    switch (type) {
        case PowerupType::SpeedBoost:
            effect.duration = config_.speedBoostDuration;
            effect.remainingTime = config_.speedBoostDuration;
            break;

        case PowerupType::Shield:
            effect.duration = config_.shieldDuration;
            effect.remainingTime = config_.shieldDuration;
            break;

        case PowerupType::Jump:
            effect.duration = 0.1f; // Very brief, just for detection
            effect.remainingTime = 0.1f;
            break;

        case PowerupType::Nitro:
            effect.duration = config_.nitroDuration;
            effect.remainingTime = config_.nitroDuration;
            break;
    }

    activePowerup_ = effect;
}

bool PowerupManager::hasActivePowerup() const {
    return activePowerup_.has_value() && activePowerup_->remainingTime > 0.0f;
}

std::optional<HeldPowerup> PowerupManager::getActivePowerup() const {
    return activePowerup_;
}

std::optional<PowerupType> PowerupManager::getHeldPowerupType() const {
    if (heldPowerup_.has_value()) {
        return heldPowerup_->type;
    }
    return std::nullopt;
}

float PowerupManager::getSpeedMultiplier() const {
    if (activePowerup_.has_value() &&
        activePowerup_->type == PowerupType::SpeedBoost &&
        activePowerup_->remainingTime > 0.0f) {
        return config_.speedBoostMultiplier;
    }
    return 1.0f;
}

float PowerupManager::getNitroForce() const {
    if (activePowerup_.has_value() &&
        activePowerup_->type == PowerupType::Nitro &&
        activePowerup_->remainingTime > 0.0f) {
        return config_.nitroForce;
    }
    return 0.0f;
}

bool PowerupManager::isShieldActive() const {
    return activePowerup_.has_value() &&
           activePowerup_->type == PowerupType::Shield &&
           activePowerup_->remainingTime > 0.0f;
}
