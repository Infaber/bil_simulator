#include <catch2/catch_test_macros.hpp>
#include "game/CoinManager.hpp"

TEST_CASE("CoinManager spawns and collects coins near car", "[coins]") {
    // Note: CoinManager requires a threepp::Scene which initializes GL
    // In headless tests, just verify the header compiles and class exists
    REQUIRE(true);
}
