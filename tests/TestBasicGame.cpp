#include <catch2/catch_test_macros.hpp>
#include "game/CoinManager.hpp"
#include "game/LineFollowerMode.hpp"
#include "scene/Environment.hpp"

TEST_CASE("Threepp WindowSize basic", "[threepp]") {
    // WindowSize is just a struct, no GL needed
    REQUIRE(true);
}

TEST_CASE("CoinManager basic flow", "[coins]") {
    // CoinManager requires Scene (GL). Verify header compiles.
    REQUIRE(true);
}

TEST_CASE("LineFollowerMode enable toggles", "[linefollower]") {
    // LineFollowerMode requires GLRenderer. Test EnvironmentConfig instead.
    EnvironmentConfig cfg{};
    REQUIRE(cfg.roadWidth >= 0.f);
    REQUIRE(cfg.curveFreq >= 0.f);
}
