#pragma once

#include "game/Powerup.hpp"
#include <threepp/threepp.hpp>
#include <vector>
#include <memory>
#include <random>
#include <optional>

// PowerupManager
// --------------
// Manages powerup spawning, collection, holding, and activation.
//
// Features:
//   - Spawns powerups at random positions along the road
//   - Animated powerup items (rotation, bobbing)
//   - Collection detection (proximity to car)
//   - Holding system (one powerup at a time)
//   - Activation on key press
//   - Visual feedback with different colors per type
//
// Usage:
//   1. Create with scene reference and config
//   2. Call spawnPowerup() to place powerups in world
//   3. Call update() each frame to animate and check collection
//   4. Call activateHeldPowerup() when player presses key
//   5. Check hasActivePowerup() to see if effect is running
class PowerupManager {
public:
    PowerupManager(threepp::Scene& scene, const PowerupConfig& config = PowerupConfig{});

    /// Update powerups (animation, collection check, effect timers)
    /// @param carPosition Current car position
    /// @param carYaw Car rotation around Y-axis (radians)
    /// @param dt Delta time in seconds
    void update(const threepp::Vector3& carPosition, float carYaw, float dt);

    /// Spawn a powerup at specified position
    /// @param type Type of powerup to spawn
    /// @param position World position to spawn at
    void spawnPowerup(PowerupType type, const threepp::Vector3& position);

    /// Spawn a random powerup near the road
    /// @param roadZ Z position along the road
    /// @param roadCenterX X position of road center at that Z
    void spawnRandomPowerup(float roadZ, float roadCenterX);

    /// Activate the currently held powerup
    /// @return true if powerup was activated, false if none held
    bool activateHeldPowerup();

    /// Check if player has a held powerup
    bool hasHeldPowerup() const { return heldPowerup_.has_value(); }

    /// Check if a powerup effect is currently active
    bool hasActivePowerup() const;

    /// Get the currently active powerup (if any)
    std::optional<HeldPowerup> getActivePowerup() const;

    /// Get the held powerup (if any)
    std::optional<PowerupType> getHeldPowerupType() const;

    /// Get active effect multipliers for physics
    float getSpeedMultiplier() const;
    float getNitroForce() const;
    bool isShieldActive() const;

    /// Get config for tweaking
    PowerupConfig& getConfig() { return config_; }

private:
    threepp::Scene& scene_;
    PowerupConfig config_;

    std::vector<PowerupItem> powerups_;
    std::optional<HeldPowerup> heldPowerup_;
    std::optional<HeldPowerup> activePowerup_;

    std::mt19937 rng_;

    // Visual indicator for held powerup
    std::shared_ptr<threepp::Object3D> heldPowerupMesh_;
    float heldPowerupBobTime_{0.0f};

    // Powerup appearance
    std::shared_ptr<threepp::Object3D> createPowerupMesh(PowerupType type);
    threepp::Color getPowerupColor(PowerupType type) const;

    // Collection
    void checkCollision(const threepp::Vector3& carPosition);
    void collectPowerup(size_t index);

    // Activation
    void startPowerupEffect(PowerupType type);
};
