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

add_executable(threepp_bib
        apps/main.cpp
        src/Car.cpp
        src/App.cpp
        src/InputHandler.cpp
        src/scene/Lights.cpp
        src/scene/Environment.cpp
)
target_include_directories(threepp_bib
    PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}/include
        ${CMAKE_CURRENT_SOURCE_DIR}/src
)
target_link_libraries(threepp_bib PUBLIC threepp::threepp)

add_executable(test_car tests/TestCar.cpp src/Car.cpp)
target_include_directories(test_car
    PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}/include
        ${CMAKE_CURRENT_SOURCE_DIR}/src
        $<TARGET_PROPERTY:Catch2::Catch2WithMain,INTERFACE_INCLUDE_DIRECTORIES>
)
target_link_libraries(test_car PUBLIC threepp::threepp Catch2::Catch2WithMain)

include(FetchContent)

# Hent Catch2 fra GitHub
FetchContent_Declare(
        Catch2
        GIT_REPOSITORY https://github.com/catchorg/Catch2.git
        GIT_TAG v3.4.0
)
FetchContent_MakeAvailable(Catch2)

enable_testing()
add_subdirectory(tests)
