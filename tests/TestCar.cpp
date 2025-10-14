#include <catch2/catch_test_macros.hpp>
#include "Car.hpp"

TEST_CASE("Car accelerates forward", "[Car]") {
    Car car;
    CarInput input;
    input.forward = true;

    car.update(input, 1.0f); // 1 sekund
    REQUIRE(car.speed > 0);
}

TEST_CASE("Car slows down with friction", "[Car]") {
    Car car;
    car.speed = 10.f;
    CarInput input; // ingen input
    car.update(input, 1.0f);
    REQUIRE(car.speed < 10.f);
}
