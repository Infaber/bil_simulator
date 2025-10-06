cmake_minimum_required(VERSION 3.16)
project(bil_simulator)

set(CMAKE_CXX_STANDARD 20)

include(FetchContent)

set(THREEPP_BUILD_TESTS OFF)
set(THREEPP_BUILD_EXAMPLES OFF)
FetchContent_Declare(
        threepp
        GIT_REPOSITORY https://github.com/markaren/threepp.git
        GIT_TAG ada259b72435e380c8e3def429fc8001233b1a8f
)

FetchContent_MakeAvailable(threepp)

add_executable(threepp_bib src/main.cpp src/Car.cpp src/App.cpp)
target_include_directories(threepp_bib PUBLIC src)
target_link_libraries(threepp_bib PUBLIC threepp::threepp)

# Test-oppsett
enable_testing()
add_executable(test_car tests/test_car.cpp src/Car.cpp)
target_include_directories(test_car PUBLIC src)
add_test(NAME test_car COMMAND test_car)
