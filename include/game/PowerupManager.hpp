/**
 * Powerup System, manages collectible items and their effects
 *
 * Handles spawning, collision detection, and activation of powerups.
 * Powerups float in the world and can be picked up by the car.
 * Player can hold one powerup and activate it with Space key.
 */

#pragma once
#include "game/Powerup.hpp"
#include <threepp/threepp.hpp>
#include <vector>
#include <memory>
#include <random>
#include <optional>

class PowerupManager {
public:
    explicit PowerupManager(threepp::Scene& scene, const PowerupConfig& config = {});

    void update(const threepp::Vector3& carPos, float carYaw, float dt);
    void spawnPowerup(PowerupType type, const threepp::Vector3& pos);
    void spawnRandomPowerup(float roadZ, float roadCenterX);
    bool activateHeldPowerup();  // Returns true if activation succeeded
    void reset();  // Clear all powerups and effects

    // Query functions
    [[nodiscard]] bool hasHeldPowerup() const { return heldPowerup_.has_value(); }
    [[nodiscard]] bool hasActivePowerup() const;  // Is an effect currently active?
    [[nodiscard]] std::optional<HeldPowerup> getActivePowerup() const;
    [[nodiscard]] std::optional<PowerupType> getHeldPowerupType() const;
    [[nodiscard]] float getSpeedMultiplier() const;  // For speed boost effect
    [[nodiscard]] float getNitroForce() const;       // For nitro acceleration
    [[nodiscard]] bool isShieldActive() const;       // For damage immunity
    PowerupConfig& getConfig() { return config_; }

private:
    threepp::Scene& scene_;
    PowerupConfig config_;
    std::vector<PowerupItem> powerups_;  // Active powerups in world
    std::optional<HeldPowerup> heldPowerup_, activePowerup_;  // Held vs currently active
    std::mt19937 rng_;
    std::shared_ptr<threepp::Object3D> heldPowerupMesh_;  // Visual attached to car
    float heldPowerupBobTime_{};  // Animation timer for floating effect

    std::shared_ptr<threepp::Object3D> createPowerupMesh(PowerupType type);
    [[nodiscard]] threepp::Color getPowerupColor(PowerupType type) const;
    void checkCollision(const threepp::Vector3& carPos);
    void collectPowerup(size_t index);
    void startPowerupEffect(PowerupType type);
};
