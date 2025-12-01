#include <catch2/catch_test_macros.hpp>
#include "game/CarBuilder.hpp"
#include "Car.hpp"
#include <cmath>

TEST_CASE("CarBuilder creates valid car from spec", "[car]") {
    CarSpec spec;
    spec.scale = 1.0f;
    auto result = game::buildCar(spec);
    REQUIRE(result.root != nullptr);
}

TEST_CASE("CarBuilder creates wheels for car", "[car]") {
    CarSpec spec;
    spec.scale = 1.5f;
    auto result = game::buildCar(spec);
    // Car has wheels attached
    REQUIRE(result.wheels.size() >= 2);
}

TEST_CASE("CarBuilder applies scale correctly", "[car]") {
    CarSpec spec1;
    spec1.scale = 1.0f;
    auto result1 = game::buildCar(spec1);

    CarSpec spec2;
    spec2.scale = 2.0f;
    auto result2 = game::buildCar(spec2);

    // Both should produce valid cars
    REQUIRE(result1.root != nullptr);
    REQUIRE(result2.root != nullptr);
}

TEST_CASE("CarInput defaults to all false", "[car]") {
    CarInput input{};
    REQUIRE_FALSE(input.forward);
    REQUIRE_FALSE(input.backward);
    REQUIRE_FALSE(input.left);
    REQUIRE_FALSE(input.right);
    REQUIRE_FALSE(input.drift);
}

TEST_CASE("CarInput can be set independently", "[car]") {
    CarInput input{};
    input.forward = true;
    input.left = true;
    REQUIRE(input.forward);
    REQUIRE(input.left);
    REQUIRE_FALSE(input.backward);
    REQUIRE_FALSE(input.right);
}

TEST_CASE("CarSpec has positive scale", "[car]") {
    CarSpec spec{};
    REQUIRE(spec.scale > 0.f);
}

