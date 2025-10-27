cmake_minimum_required(VERSION 3.16)
project(bil_simulator)

set(CMAKE_CXX_STANDARD 20)

include(FetchContent)

# threepp
set(THREEPP_BUILD_TESTS OFF)
set(THREEPP_BUILD_EXAMPLES OFF)
FetchContent_Declare(
        threepp
        GIT_REPOSITORY https://github.com/markaren/threepp.git
        GIT_TAG ada259b72435e380c8e3def429fc8001233b1a8f
)
FetchContent_MakeAvailable(threepp)

# Catch2
FetchContent_Declare(
        Catch2
        GIT_REPOSITORY https://github.com/catchorg/Catch2.git
        GIT_TAG v3.4.0
)
FetchContent_MakeAvailable(Catch2)

add_executable(threepp_bib
        apps/main.cpp
        src/Car.cpp
        src/App.cpp
        src/InputHandler.cpp
        src/scene/Lights.cpp
        src/scene/Environment.cpp
        src/scene/TerrainStreamer.cpp
        src/scene/Sky.cpp
        src/game/CarCatalog.cpp
        src/game/CarSelection.cpp
        # Collision and BVH
        src/physics/CollisionSystem.cpp
        src/thirdparty/bvh/BVH.cpp
)

# Make project source dir available at runtime for asset lookup (normalize slashes)
string(REPLACE "\\" "/" PROJECT_SOURCE_DIR_ESCAPED "${CMAKE_SOURCE_DIR}")
target_compile_definitions(threepp_bib PRIVATE PROJECT_SOURCE_DIR="${PROJECT_SOURCE_DIR_ESCAPED}")

target_include_directories(threepp_bib
    PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}/include
        ${CMAKE_CURRENT_SOURCE_DIR}/src
)
target_link_libraries(threepp_bib PUBLIC threepp::threepp)

# Tests
enable_testing()
add_subdirectory(tests)
