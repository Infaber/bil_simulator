#pragma once
#include <threepp/threepp.hpp>
#include <memory>

enum class PowerupType { SpeedBoost, Shield, Jump, Nitro };

struct PowerupItem {
    PowerupType type;
    threepp::Vector3 position;
    std::shared_ptr<threepp::Object3D> mesh;
    float rotationSpeed{3.f}, bobHeight{0.6f}, bobSpeed{2.5f}, initialY{}, animTime{};
    bool collected{};
};

struct HeldPowerup {
    PowerupType type{PowerupType::SpeedBoost};
    bool active{};
    float duration{}, remainingTime{};
};

struct PowerupConfig {
    float speedBoostMultiplier{2.f}, speedBoostDuration{3.f}, shieldDuration{5.f};
    float jumpForce{15.f}, nitroForce{50.f}, nitroDuration{1.5f};
};
