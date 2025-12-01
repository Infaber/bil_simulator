#include <catch2/catch_test_macros.hpp>
#include "scene/TerrainStreamer.hpp"
#include "scene/Environment.hpp"
#include <threepp/threepp.hpp>
#include <cmath>

TEST_CASE("TerrainStreamer centerline matches config sine wave", "[terrain]") {
    auto scene = threepp::Scene::create();
    EnvironmentConfig cfg{};
    cfg.curveAmp = 5.f; cfg.curveFreq = 0.02f; cfg.roadSegment = 10.f; cfg.groundSize = 60.f;
    TerrainStreamer streamer(*scene, cfg);

    const float z = 100.f;
    const float expectedX = cfg.curveAmp * std::sin(cfg.curveFreq * z);
    const float actualX = streamer.getCenterlineX(z);
    REQUIRE(std::fabs(actualX - expectedX) < 0.001f);
}

TEST_CASE("TerrainStreamer centerline at origin is zero for straight road", "[terrain]") {
    auto scene = threepp::Scene::create();
    EnvironmentConfig cfg{};
    cfg.curveAmp = 0.f; cfg.curveFreq = 0.f;
    TerrainStreamer streamer(*scene, cfg);
    REQUIRE(streamer.getCenterlineX(0.f) == 0.f);
}

TEST_CASE("TerrainStreamer handles negative Z coordinates", "[terrain]") {
    auto scene = threepp::Scene::create();
    EnvironmentConfig cfg{};
    cfg.curveAmp = 3.f; cfg.curveFreq = 0.01f;
    TerrainStreamer streamer(*scene, cfg);

    const float z = -50.f;
    const float expectedX = cfg.curveAmp * std::sin(cfg.curveFreq * z);
    const float actualX = streamer.getCenterlineX(z);
    REQUIRE(std::fabs(actualX - expectedX) < 0.001f);
}

TEST_CASE("TerrainStreamer update handles player movement", "[terrain]") {
    auto scene = threepp::Scene::create();
    EnvironmentConfig cfg{};
    TerrainStreamer streamer(*scene, cfg);

    threepp::Vector3 playerPos(0.f, 0.f, 100.f);
    streamer.update(playerPos);
    // Ensure no crash
    REQUIRE(true);
}

TEST_CASE("TerrainStreamer centerline continuous across chunks", "[terrain]") {
    auto scene = threepp::Scene::create();
    EnvironmentConfig cfg{};
    cfg.curveAmp = 4.f; cfg.curveFreq = 0.015f;
    TerrainStreamer streamer(*scene, cfg);

    // Check continuity at chunk boundary
    const float z1 = 199.9f;
    const float z2 = 200.1f;
    const float x1 = streamer.getCenterlineX(z1);
    const float x2 = streamer.getCenterlineX(z2);
    // Should be very close
    REQUIRE(std::fabs(x2 - x1) < 0.5f);
}

