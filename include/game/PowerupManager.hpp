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
    bool activateHeldPowerup();
    void reset();

    [[nodiscard]] bool hasHeldPowerup() const { return heldPowerup_.has_value(); }
    [[nodiscard]] bool hasActivePowerup() const;
    [[nodiscard]] std::optional<HeldPowerup> getActivePowerup() const;
    [[nodiscard]] std::optional<PowerupType> getHeldPowerupType() const;
    [[nodiscard]] float getSpeedMultiplier() const;
    [[nodiscard]] float getNitroForce() const;
    [[nodiscard]] bool isShieldActive() const;
    PowerupConfig& getConfig() { return config_; }

private:
    threepp::Scene& scene_;
    PowerupConfig config_;
    std::vector<PowerupItem> powerups_;
    std::optional<HeldPowerup> heldPowerup_, activePowerup_;
    std::mt19937 rng_;
    std::shared_ptr<threepp::Object3D> heldPowerupMesh_;
    float heldPowerupBobTime_{};

    std::shared_ptr<threepp::Object3D> createPowerupMesh(PowerupType type);
    [[nodiscard]] threepp::Color getPowerupColor(PowerupType type) const;
    void checkCollision(const threepp::Vector3& carPos);
    void collectPowerup(size_t index);
    void startPowerupEffect(PowerupType type);
};
