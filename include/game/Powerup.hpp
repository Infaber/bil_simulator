#pragma once

#include <threepp/threepp.hpp>
#include <memory>
#include <string>

// Powerup Types
enum class PowerupType {
    SpeedBoost,      // Temporary speed increase
    Shield,          // Invincibility for short time
    Jump,            // Launch car upward
    Nitro            // Massive acceleration burst
};

// Powerup Item in the world
struct PowerupItem {
    PowerupType type;
    threepp::Vector3 position;
    std::shared_ptr<threepp::Mesh> mesh;
    float rotationSpeed{3.0f};     // Faster rotation
    float bobHeight{0.6f};          // Higher bobbing (more visible)
    float bobSpeed{2.5f};           // Faster bobbing
    float initialY{0.0f};
    bool collected{false};
};

// Powerup held by player
struct HeldPowerup {
    PowerupType type;
    bool active{false};
    float duration{0.0f};
    float remainingTime{0.0f};
};

// Powerup configuration
struct PowerupConfig {
    // SpeedBoost
    float speedBoostMultiplier{1.5f};
    float speedBoostDuration{3.0f};

    // Shield
    float shieldDuration{5.0f};

    // Jump
    float jumpForce{15.0f};

    // Nitro
    float nitroForce{50.0f};
    float nitroDuration{1.5f};
};

