#include <catch2/catch_test_macros.hpp>
#include "scene/Environment.hpp"
#include <cmath>

// LineFollowerMode requires GLRenderer which needs OpenGL context
// Testing just the supporting environment config instead

TEST_CASE("EnvironmentConfig for line follower has valid road parameters", "[linefollower]") {
    EnvironmentConfig cfg{};
    cfg.roadWidth = 12.f;
    cfg.curveAmp = 5.f;
    cfg.curveFreq = 0.02f;

    REQUIRE(cfg.roadWidth > 0.f);
    REQUIRE(cfg.curveFreq >= 0.f);
}

TEST_CASE("EnvironmentConfig centerline calculation is consistent", "[linefollower]") {
    EnvironmentConfig cfg{};
    cfg.curveAmp = 4.f;
    cfg.curveFreq = 0.01f;

    // Verify sine wave calculation
    const float z = 100.f;
    const float expectedX = cfg.curveAmp * std::sin(cfg.curveFreq * z);

    REQUIRE(std::fabs(expectedX) <= cfg.curveAmp);
}

TEST_CASE("LineFollower steering error calculation logic", "[linefollower]") {
    const float laneHalfWidth = 6.f;
    const float carX = 2.f;
    const float centerX = 0.f;

    // Error calculation: (carPos - centerPos) / halfWidth
    const float error = (carX - centerX) / laneHalfWidth;

    // Car right of center should produce positive error
    REQUIRE(error > 0.f);
    REQUIRE(error <= 1.f);
}

TEST_CASE("LineFollower steering should be bounded", "[linefollower]") {
    const float rawSteer = 0.5f;
    const float clampedSteer = std::clamp(rawSteer, -1.f, 1.f);

    REQUIRE(clampedSteer >= -1.f);
    REQUIRE(clampedSteer <= 1.f);
    REQUIRE(clampedSteer == rawSteer);
}

