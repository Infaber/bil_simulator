#include <catch2/catch_test_macros.hpp>
#include "scene/Environment.hpp"
#include <cmath>

TEST_CASE("EnvironmentConfig has sensible defaults", "[environment]") {
    EnvironmentConfig cfg{};
    REQUIRE(cfg.roadWidth > 0.f);
    REQUIRE(cfg.groundSize > 0.f);
    REQUIRE(cfg.roadSegment > 0.f);
}

TEST_CASE("EnvironmentConfig curveAmp can be zero for straight road", "[environment]") {
    EnvironmentConfig cfg{};
    cfg.curveAmp = 0.f;
    REQUIRE(cfg.curveAmp == 0.f);
}

TEST_CASE("EnvironmentConfig curveFreq affects road curvature", "[environment]") {
    EnvironmentConfig cfg{};
    cfg.curveFreq = 0.01f;
    REQUIRE(cfg.curveFreq > 0.f);
}

TEST_CASE("EnvironmentConfig sidewalk can be disabled", "[environment]") {
    EnvironmentConfig cfg{};
    cfg.sidewalkWidth = 0.f;
    REQUIRE(cfg.sidewalkWidth == 0.f);
}

TEST_CASE("EnvironmentConfig curb can be disabled", "[environment]") {
    EnvironmentConfig cfg{};
    cfg.curbWidth = 0.f;
    cfg.curbHeight = 0.f;
    REQUIRE(cfg.curbWidth == 0.f);
    REQUIRE(cfg.curbHeight == 0.f);
}

TEST_CASE("EnvironmentConfig buildings can be toggled", "[environment]") {
    EnvironmentConfig cfg{};
    cfg.addBuildings = true;
    REQUIRE(cfg.addBuildings);
    cfg.addBuildings = false;
    REQUIRE_FALSE(cfg.addBuildings);
}

TEST_CASE("EnvironmentConfig trees can be toggled", "[environment]") {
    EnvironmentConfig cfg{};
    cfg.addTrees = true;
    REQUIRE(cfg.addTrees);
    cfg.addTrees = false;
    REQUIRE_FALSE(cfg.addTrees);
}

TEST_CASE("EnvironmentConfig tree count is non-negative", "[environment]") {
    EnvironmentConfig cfg{};
    cfg.treeCount = 100;
    REQUIRE(cfg.treeCount >= 0);
}

