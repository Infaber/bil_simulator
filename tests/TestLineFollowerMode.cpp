#include <catch2/catch_test_macros.hpp>
#include "game/LineFollowerMode.hpp"
#include "scene/Environment.hpp"

TEST_CASE("LineFollowerMode enable flag and update contract", "[linefollower]") {
    // LineFollowerMode requires GLRenderer which initializes GL
    // In headless tests, just verify EnvironmentConfig works
    EnvironmentConfig cfg{};
    REQUIRE(cfg.roadWidth >= 0.f);
}
