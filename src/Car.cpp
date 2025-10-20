#include "Car.hpp"
#include <algorithm>
#include <cmath>

// Ensure cmath overloads are visible on MSVC
using std::cos;
using std::sin;

namespace {
    constexpr float clampf(float v, float lo, float hi) {
        return v < lo ? lo : (v > hi ? hi : v);
    }
}

void Car::update(const CarInput& input, float dt) {

    // Akselerasjon / brems
    if (input.forward) {
        speed += accel * dt;
    } else if (input.backward) {
        speed -= brake * dt;
    } else {
        // friksjon trekker farten mot 0
        if (speed > 0) speed = std::max(0.f, speed - friction * dt);
        else if (speed < 0) speed = std::min(0.f, speed + friction * dt);
    }

    // Begrens toppfart
    speed = clampf(speed, -maxSpeed * 0.5f, maxSpeed);

    // Rotasjon (sving)
    float turnFactor = std::min(1.f, std::abs(speed) / maxSpeed);
    if (input.left) yaw += turnRate * turnFactor * dt;
    if (input.right) yaw -= turnRate * turnFactor * dt;

    // Bevegelse
    x += sin(yaw) * speed * dt;
    z += cos(yaw) * speed * dt;
}

void Car::reset() {
    x = z = yaw = speed = 0.f;
}
