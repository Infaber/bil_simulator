#pragma once

#include "game/Powerup.hpp"
#include <threepp/threepp.hpp>
#include <vector>
#include <memory>
#include <random>
#include <optional>

// PowerupManager: spawn, animate, collect, hold & activate powerups.
class PowerupManager {
public:
    explicit PowerupManager(threepp::Scene& scene, const PowerupConfig& config = PowerupConfig{});

    void update(const threepp::Vector3& carPosition, float carYaw, float dt); // animate & timers
    void spawnPowerup(PowerupType type, const threepp::Vector3& position);
    void spawnRandomPowerup(float roadZ, float roadCenterX);
    bool activateHeldPowerup();

    [[nodiscard]] bool hasHeldPowerup() const { return heldPowerup_.has_value(); }
    [[nodiscard]] bool hasActivePowerup() const;
    [[nodiscard]] std::optional<HeldPowerup> getActivePowerup() const;
    [[nodiscard]] std::optional<PowerupType> getHeldPowerupType() const;

    [[nodiscard]] float getSpeedMultiplier() const; // SpeedBoost effect
    [[nodiscard]] float getNitroForce() const;      // Nitro impulse
    [[nodiscard]] bool isShieldActive() const;      // Shield active

    PowerupConfig& getConfig() { return config_; }

private:
    threepp::Scene& scene_;
    PowerupConfig config_{};

    std::vector<PowerupItem> powerups_;
    std::optional<HeldPowerup> heldPowerup_;
    std::optional<HeldPowerup> activePowerup_;
    std::mt19937 rng_;

    std::shared_ptr<threepp::Object3D> heldPowerupMesh_;
    float heldPowerupBobTime_{0.f};

    std::shared_ptr<threepp::Object3D> createPowerupMesh(PowerupType type);
    [[nodiscard]] threepp::Color getPowerupColor(PowerupType type) const;
    void checkCollision(const threepp::Vector3& carPosition);
    void collectPowerup(size_t index);
    void startPowerupEffect(PowerupType type);
};
