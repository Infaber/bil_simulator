#pragma once

#include <threepp/threepp.hpp>
#include <memory>

enum class PowerupType { SpeedBoost, Shield, Jump, Nitro };

struct PowerupItem {
    PowerupType type;
    threepp::Vector3 position;
    std::shared_ptr<threepp::Object3D> mesh;
    float rotationSpeed{3.f};
    float bobHeight{0.6f};
    float bobSpeed{2.5f};
    float initialY{0.f};
    float animTime{0.f};
    bool collected{false};
};

struct HeldPowerup {
    PowerupType type{PowerupType::SpeedBoost};
    bool active{false};
    float duration{0.f};
    float remainingTime{0.f};
};

struct PowerupConfig {
    float speedBoostMultiplier{2.f};
    float speedBoostDuration{3.f};
    float shieldDuration{5.f};
    float jumpForce{15.f};
    float nitroForce{50.f};
    float nitroDuration{1.5f};
};
