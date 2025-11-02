#include "game/PowerupManager.hpp"
#include <cmath>
#include <iostream>

using namespace threepp;

PowerupManager::PowerupManager(Scene& scene, const PowerupConfig& config)
    : scene_(scene), config_(config), rng_(std::random_device{}()) {}

std::shared_ptr<Mesh> PowerupManager::createPowerupMesh(PowerupType type) {
    // Create glowing cube for now (can be replaced with OBJ later)
    auto geometry = BoxGeometry::create(0.8f, 0.8f, 0.8f);
    auto material = MeshPhongMaterial::create();

    material->color = getPowerupColor(type);
    material->emissive = getPowerupColor(type);
    material->emissiveIntensity = 0.5f;
    material->shininess = 100;

    auto mesh = Mesh::create(geometry, material);
    mesh->castShadow = false; // Don't cast shadows for powerups
    mesh->receiveShadow = false;

    return mesh;
}

Color PowerupManager::getPowerupColor(PowerupType type) const {
    switch (type) {
        case PowerupType::SpeedBoost:
            return Color(0.0f, 0.8f, 1.0f); // Cyan
        case PowerupType::Shield:
            return Color(1.0f, 0.8f, 0.0f); // Gold
        case PowerupType::Jump:
            return Color(0.5f, 1.0f, 0.5f); // Light green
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
    item.collected = false;

    scene_.add(item.mesh);
    powerups_.push_back(item);

    std::cout << "[PowerupManager] Spawned powerup at ("
              << position.x << ", " << position.y << ", " << position.z << ")\n";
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

        // Rotate
        powerup.mesh->rotation.y += powerup.rotationSpeed * dt;

        // Bob up and down
        static float time = 0.0f;
        time += dt;
        float bobOffset = std::sin(time * powerup.bobSpeed) * powerup.bobHeight;
        powerup.mesh->position.y = powerup.initialY + bobOffset;
    }

    // Update held powerup visual (follows car)
    if (heldPowerupMesh_ && heldPowerup_.has_value()) {
        heldPowerupBobTime_ += dt;

        // Position behind and above the car (relative to car's orientation)
        const float offsetBehind = -3.0f;  // Behind car
        const float offsetUp = 2.5f;       // Above car

        // Calculate position in car's local space
        const float cosYaw = std::cos(carYaw);
        const float sinYaw = std::sin(carYaw);

        // Transform offset from car local to world space
        const float worldOffsetX = sinYaw * offsetBehind;
        const float worldOffsetZ = cosYaw * offsetBehind;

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
            std::cout << "[PowerupManager] Powerup effect ended\n";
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
    if (heldPowerup_.has_value()) {
        std::cout << "[PowerupManager] Replaced held powerup\n";
    }

    heldPowerup_ = HeldPowerup{powerup.type, false, 0.0f, 0.0f};

    // Create visual indicator (smaller version that follows car)
    heldPowerupMesh_ = createPowerupMesh(powerup.type);
    heldPowerupMesh_->scale.set(0.5f, 0.5f, 0.5f); // Smaller
    scene_.add(heldPowerupMesh_);

    std::cout << "[PowerupManager] Collected powerup! Press SPACE to activate.\n";
}

bool PowerupManager::activateHeldPowerup() {
    std::cout << "[PowerupManager] activateHeldPowerup called. hasHeld="
              << heldPowerup_.has_value() << std::endl;

    if (!heldPowerup_.has_value()) {
        std::cout << "[PowerupManager] No powerup held, cannot activate\n";
        return false;
    }

    std::cout << "[PowerupManager] Activating powerup type: "
              << static_cast<int>(heldPowerup_->type) << std::endl;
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
            std::cout << "[PowerupManager] SPEED BOOST activated! (" << effect.duration << "s)\n";
            break;

        case PowerupType::Shield:
            effect.duration = config_.shieldDuration;
            effect.remainingTime = config_.shieldDuration;
            std::cout << "[PowerupManager] SHIELD activated! (" << effect.duration << "s)\n";
            break;

        case PowerupType::Jump:
            effect.duration = 0.1f; // Very brief, just for detection
            effect.remainingTime = 0.1f;
            std::cout << "[PowerupManager] JUMP activated!\n";
            break;

        case PowerupType::Nitro:
            effect.duration = config_.nitroDuration;
            effect.remainingTime = config_.nitroDuration;
            std::cout << "[PowerupManager] NITRO activated! (" << effect.duration << "s)\n";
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

