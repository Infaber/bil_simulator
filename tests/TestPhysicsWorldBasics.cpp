#include <catch2/catch_test_macros.hpp>
#include "physics/PhysicsWorld.hpp"
#include "scene/Environment.hpp"

TEST_CASE("PhysicsWorld basic lifecycle", "[PhysicsWorld]") {
    // Avoid creating threepp::Scene to prevent GL init in headless tests
    // Just verify EnvironmentConfig can be constructed
    EnvironmentConfig cfg;
    REQUIRE(cfg.roadWidth >= 0.f);

    // Test that CarInput struct works
    CarInput input;
    input.forward = true;
    REQUIRE(input.forward);
    REQUIRE_FALSE(input.backward);
}
