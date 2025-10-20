#pragma once

// CarInput
// ---------
// Simple digital input state for the car controller.
// The App toggles these on key press/release; Car::update consumes them.
struct CarInput {
    bool forward{false};
    bool backward{false};
    bool left{false};
    bool right{false};
};

// Car
// ----
// Minimal kinematic car model with:
// - Scalar speed subject to acceleration, braking and friction
// - Yaw-based turning scaled by current speed (less steering at low speeds)
// - Position integrated in XZ plane using yaw and speed
class Car {
public:
    // World pose/state
    float x{0.f};      // world X position
    float z{0.f};      // world Z position
    float yaw{0.f};    // heading in radians (rotation around Y)
    float speed{0.f};  // current forward speed (m/s)

    // Tuning parameters
    float maxSpeed{100.f};   // max forward speed (m/s)
    float accel{140.f};      // throttle acceleration (m/s^2)
    float brake{150.f};      // braking deceleration (m/s^2)
    float friction{4.f};    // passive drag toward 0 speed (m/s^2)
    float turnRate{2.f};    // base yaw rate (rad/s) at full speed

    // Advance the car state by dt seconds using simple physics.
    // - forward/backward adjusts speed with accel/brake
    // - friction biases speed toward zero when no input
    // - left/right turns proportionally to |speed| / maxSpeed
    // - x/z updated from yaw and speed
    void update(const CarInput& input, float dt);

    // Reset state to origin with zero speed and yaw.
    void reset();
};
