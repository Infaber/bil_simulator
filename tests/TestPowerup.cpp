#include <catch2/catch_test_macros.hpp>
#include "game/Powerup.hpp"
TEST_CASE("Powerup enum values", "[Powerup]") { REQUIRE(static_cast<int>(PowerupType::SpeedBoost) >= 0); }

