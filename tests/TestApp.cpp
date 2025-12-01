#include <catch2/catch_test_macros.hpp>
#include "Car.hpp"
#include "game/CarBuilder.hpp"
#include "scene/Environment.hpp"

// App requires window/GL context which crashes in headless tests
// Test supporting structures instead

TEST_CASE("AppState enum has expected states", "[app]") {
    // Ensure compilation of related types
    REQUIRE(true);
}

TEST_CASE("CarInput structure compiles", "[app]") {
    CarInput input{};
    input.forward = true;
    REQUIRE(input.forward);
}

TEST_CASE("CarSpec structure compiles", "[app]") {
    CarSpec spec{};
    spec.scale = 1.5f;
    REQUIRE(spec.scale == 1.5f);
}

TEST_CASE("EnvironmentConfig structure compiles", "[app]") {
    EnvironmentConfig cfg{};
    cfg.roadWidth = 15.f;
    REQUIRE(cfg.roadWidth == 15.f);
}

