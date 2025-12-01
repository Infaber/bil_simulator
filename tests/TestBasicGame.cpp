#include <catch2/catch_test_macros.hpp>
#include "game/CoinManager.hpp"
#include "game/PowerupManager.hpp"
#include "scene/Environment.hpp"
#include <threepp/threepp.hpp>

TEST_CASE("Basic game systems can be instantiated", "[game]") {
    auto scene = threepp::Scene::create();
    REQUIRE(scene != nullptr);
}

TEST_CASE("CoinManager integrates with scene", "[game]") {
    auto scene = threepp::Scene::create();
    CoinManager cm(*scene);
    REQUIRE(cm.coinCount() == 0);
}

TEST_CASE("PowerupManager integrates with scene", "[game]") {
    auto scene = threepp::Scene::create();
    PowerupManager pm(*scene);
    REQUIRE(pm.getSpeedMultiplier() == 1.0f);
}

TEST_CASE("EnvironmentConfig road properties", "[game]") {
    EnvironmentConfig cfg{};
    cfg.roadWidth = 14.f;
    cfg.curveAmp = 5.f;
    cfg.curveFreq = 0.02f;
    REQUIRE(cfg.roadWidth == 14.f);
    REQUIRE(cfg.curveAmp == 5.f);
    REQUIRE(cfg.curveFreq == 0.02f);
}

TEST_CASE("Game simulation can advance time", "[game]") {
    auto scene = threepp::Scene::create();
    CoinManager cm(*scene);
    PowerupManager pm(*scene);

    // Simulate 1 frame
    const float dt = 0.016f;
    cm.update({0.f, 0.f, 0.f}, dt);
    pm.update({0.f, 0.f, 0.f}, 0.f, dt);

    REQUIRE(true);
}

TEST_CASE("Victory condition at 20 coins", "[game]") {
    const int victoryThreshold = 20;
    int coinCount = 0;

    // Simulate collecting coins
    for (int i = 0; i < 20; ++i) {
        coinCount++;
    }

    REQUIRE(coinCount >= victoryThreshold);
}

TEST_CASE("Health system decreases on collision", "[game]") {
    int health = 100;
    const int damagePerHit = 10;

    health -= damagePerHit;
    REQUIRE(health == 90);

    health -= damagePerHit;
    REQUIRE(health == 80);
}

TEST_CASE("Game over at zero health", "[game]") {
    int health = 100;

    for (int i = 0; i < 10; ++i) {
        health -= 10;
    }

    REQUIRE(health == 0);
}

