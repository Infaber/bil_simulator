#include <catch2/catch_test_macros.hpp>
#include "game/Powerup.hpp"

TEST_CASE("PowerupType enum has expected values", "[powerup]") {
    PowerupType jump = PowerupType::Jump;
    PowerupType nitro = PowerupType::Nitro;
    PowerupType speedBoost = PowerupType::SpeedBoost;
    PowerupType shield = PowerupType::Shield;
    // Just ensure compilation and assignment work
    REQUIRE(jump != nitro);
    REQUIRE(nitro != speedBoost);
    REQUIRE(speedBoost != shield);
}

TEST_CASE("PowerupConfig has positive forces", "[powerup]") {
    PowerupConfig cfg{};
    REQUIRE(cfg.jumpForce > 0.f);
    REQUIRE(cfg.nitroForce > 0.f);
    REQUIRE(cfg.nitroDuration > 0.f);
}

TEST_CASE("PowerupConfig jump force can be modified", "[powerup]") {
    PowerupConfig cfg{};
    cfg.jumpForce = 20.f;
    REQUIRE(cfg.jumpForce == 20.f);
}

TEST_CASE("PowerupConfig nitro duration can be modified", "[powerup]") {
    PowerupConfig cfg{};
    cfg.nitroDuration = 2.5f;
    REQUIRE(cfg.nitroDuration == 2.5f);
}

TEST_CASE("HeldPowerup has type and timer", "[powerup]") {
    HeldPowerup hp;
    hp.type = PowerupType::Jump;
    hp.remainingTime = 1.5f;
    REQUIRE(hp.remainingTime == 1.5f);
}

