#include <catch2/catch_test_macros.hpp>
#include "game/Powerup.hpp"

TEST_CASE("PowerupType enum has expected values", "[powerup]") {
    PowerupType jump = PowerupType::Jump;
    PowerupType speedBoost = PowerupType::SpeedBoost;
    PowerupType shield = PowerupType::Shield;
    // Just ensure compilation and assignment work
    REQUIRE(jump != speedBoost);
    REQUIRE(speedBoost != shield);
    REQUIRE(shield != jump);
}

TEST_CASE("PowerupConfig has positive forces", "[powerup]") {
    PowerupConfig cfg{};
    REQUIRE(cfg.jumpForce > 0.f);
}

TEST_CASE("PowerupConfig jump force can be modified", "[powerup]") {
    PowerupConfig cfg{};
    cfg.jumpForce = 20.f;
    REQUIRE(cfg.jumpForce == 20.f);
}


TEST_CASE("HeldPowerup has type and timer", "[powerup]") {
    HeldPowerup hp;
    hp.type = PowerupType::Jump;
    hp.remainingTime = 1.5f;
    REQUIRE(hp.remainingTime == 1.5f);
}

