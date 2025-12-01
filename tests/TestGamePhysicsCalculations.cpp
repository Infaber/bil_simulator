#include <catch2/catch_test_macros.hpp>
#include <cmath>

// Game physics formulas
float calculateKineticEnergy(float mass, float velocity) {
    return 0.5f * mass * velocity * velocity;
}

float calculatePotentialEnergy(float mass, float height, float gravity = 9.81f) {
    return mass * gravity * height;
}

float calculateMomentum(float mass, float velocity) {
    return mass * velocity;
}

float calculateAcceleration(float force, float mass) {
    return force / mass;
}

TEST_CASE("Kinetic energy calculation", "[physics][formulas]") {
    float ke = calculateKineticEnergy(1000.f, 25.f);
    REQUIRE(std::fabs(ke - 312500.f) < 1.f);
}

TEST_CASE("Potential energy calculation", "[physics][formulas]") {
    float pe = calculatePotentialEnergy(1500.f, 10.f);
    REQUIRE(std::fabs(pe - 147150.f) < 10.f);
}

TEST_CASE("Momentum calculation", "[physics][formulas]") {
    float momentum = calculateMomentum(1500.f, 25.f);
    REQUIRE(momentum == 37500.f);
}

TEST_CASE("Acceleration from force", "[physics][formulas]") {
    float accel = calculateAcceleration(5000.f, 1000.f);
    REQUIRE(accel == 5.f);
}

TEST_CASE("Zero velocity gives zero kinetic energy", "[physics][formulas]") {
    float ke = calculateKineticEnergy(1000.f, 0.f);
    REQUIRE(ke == 0.f);
}

TEST_CASE("Zero height gives zero potential energy", "[physics][formulas]") {
    float pe = calculatePotentialEnergy(1000.f, 0.f);
    REQUIRE(pe == 0.f);
}

TEST_CASE("Double velocity quadruples kinetic energy", "[physics][formulas]") {
    float ke1 = calculateKineticEnergy(1000.f, 10.f);
    float ke2 = calculateKineticEnergy(1000.f, 20.f);
    REQUIRE(std::fabs(ke2 / ke1 - 4.f) < 0.01f);
}

TEST_CASE("Double mass doubles momentum", "[physics][formulas]") {
    float m1 = calculateMomentum(1000.f, 10.f);
    float m2 = calculateMomentum(2000.f, 10.f);
    REQUIRE(std::fabs(m2 / m1 - 2.f) < 0.01f);
}

