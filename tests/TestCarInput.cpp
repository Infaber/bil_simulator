#include <catch2/catch_test_macros.hpp>
#include "Car.hpp"
TEST_CASE("CarInput defaults", "[CarInput]") { CarInput in; REQUIRE_FALSE(in.forward); REQUIRE_FALSE(in.backward); }

