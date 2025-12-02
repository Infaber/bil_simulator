/**
 * Powerup Data Structures
 * Defines powerup types, properties, and configuration.
 */

#pragma once
#include <threepp/threepp.hpp>
#include <memory>

// Available powerup types
enum class PowerupType { SpeedBoost, SizeUp, Jump, Nitro };

// A powerup object in the world
struct PowerupItem {
    PowerupType type;
    threepp::Vector3 position;
    std::shared_ptr<threepp::Object3D> mesh;
    float rotationSpeed{3.f};   // Rotation speed (rad/s)
    float bobHeight{0.6f};      // Vertical bob amplitude
    float bobSpeed{2.5f};       // Bob frequency
    float initialY{};           // Starting Y position
    float animTime{};           // Animation timer
    bool collected{};           // Has player picked this up?
};

// A powerup that the player is holding/using
struct HeldPowerup {
    PowerupType type{PowerupType::SpeedBoost};
    bool active{};              // Currently being used?
    float duration{};           // Total effect duration
    float remainingTime{};      // Time left on active effect
};

// Powerup effect parameters (tunable)
struct PowerupConfig {
    float speedBoostMultiplier{10.f};   // Max speed multiplier
    float speedBoostDuration{5.f};     // Seconds
    float sizeUpDuration{5.f};         // Seconds of enlarged car effect
    float sizeUpScale{2.f};           // Scale multiplier when active
    float jumpForce{18000.f};          // Upward impulse for jump (Newton-seconds) - HUGE jump
    float nitroForce{200.f};            // Acceleration boost
    float nitroDuration{1.5f};         // Seconds
};
