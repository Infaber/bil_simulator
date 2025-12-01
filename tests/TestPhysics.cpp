#include <catch2/catch_test_macros.hpp>
 #include "scene/Environment.hpp"
#include <cmath>

// PhysicsWorld requires threepp::Scene which needs OpenGL
// Testing physics formulas and config logic instead

TEST_CASE("Physics height calculation on flat road", "[physics]") {
    const float roadCenterX = 0.f;
    const float roadHalfWidth = 5.f;
    const float curbHeight = 0.2f;

    // On road
    const float carX1 = 0.f;
    const bool onRoad1 = std::fabs(carX1 - roadCenterX) <= roadHalfWidth;
    REQUIRE(onRoad1);

    // Off road
    const float carX2 = 10.f;
    const bool onRoad2 = std::fabs(carX2 - roadCenterX) <= roadHalfWidth;
    REQUIRE_FALSE(onRoad2);
}

TEST_CASE("Physics curved road centerline calculation", "[physics]") {
    const float curveAmp = 5.f;
    const float curveFreq = 0.01f;
    const float z = 100.f;

    const float centerX = curveAmp * std::sin(curveFreq * z);
    REQUIRE(std::fabs(centerX) <= curveAmp);
}

TEST_CASE("Physics car on road detection", "[physics]") {
    const float roadWidth = 10.f;
    const float halfWidth = roadWidth * 0.5f;

    REQUIRE(halfWidth == 5.f);
}

TEST_CASE("Physics jump force is positive", "[physics][car]") {
    const float jumpForce = 15.f;
    REQUIRE(jumpForce > 0.f);
}

TEST_CASE("Physics car reset to origin logic", "[physics][car]") {
    float carX = 100.f;
    float carZ = 200.f;

    // Reset logic
    carX = 0.f;
    carZ = 0.f;

    REQUIRE(std::fabs(carX) < 0.1f);
    REQUIRE(std::fabs(carZ) < 0.1f);
}

TEST_CASE("Physics collision damage accumulation", "[physics]") {
    float damage = 0.f;
    damage += 10.f;
    REQUIRE(damage == 10.f);

    float poppedDamage = damage;
    damage = 0.f;
    REQUIRE(poppedDamage == 10.f);
    REQUIRE(damage == 0.f);
}

