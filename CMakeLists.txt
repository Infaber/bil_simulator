cmake_minimum_required(VERSION 3.16)
project(bil_simulator)

set(CMAKE_CXX_STANDARD 20)

include(FetchContent)

# --- threepp ---
set(THREEPP_BUILD_TESTS OFF)
set(THREEPP_BUILD_EXAMPLES OFF)
FetchContent_Declare(
        threepp
        GIT_REPOSITORY https://github.com/markaren/threepp.git
        GIT_TAG ada259b72435e380c8e3def429fc8001233b1a8f
)
FetchContent_MakeAvailable(threepp)

# --- Catch2 ---
FetchContent_Declare(
        Catch2
        GIT_REPOSITORY https://github.com/catchorg/Catch2.git
        GIT_TAG v3.4.0
)
FetchContent_MakeAvailable(Catch2)

# --- Bullet Physics ---
set(BULLET_BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(BULLET_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
set(BULLET_BUILD_BULLET2_DEMOS OFF CACHE BOOL "" FORCE)
set(BULLET_BUILD_CPU_DEMOS OFF CACHE BOOL "" FORCE)
set(BULLET_BUILD_OPENGL3_DEMOS OFF CACHE BOOL "" FORCE)

FetchContent_Declare(
        bullet
        GIT_REPOSITORY https://github.com/bulletphysics/bullet3.git
        GIT_TAG master
        GIT_SHALLOW TRUE
)
FetchContent_MakeAvailable(bullet)

# After fetching Bullet, make its headers available project-wide
include_directories(${bullet_SOURCE_DIR}/src)

# --- Executable ---
add_executable(threepp_bib
        apps/main.cpp
        src/App.cpp
        src/InputHandler.cpp
        src/scene/Lights.cpp
        src/scene/Environment.cpp
        src/scene/TerrainStreamer.cpp
        src/scene/Sky.cpp
        src/game/CarCatalog.cpp
        src/game/CarSelection.cpp
        src/physics/PhysicsWorld.cpp
)

# Make project source dir available at runtime for asset lookup
string(REPLACE "\\" "/" PROJECT_SOURCE_DIR_ESCAPED "${CMAKE_SOURCE_DIR}")
target_compile_definitions(threepp_bib PRIVATE PROJECT_SOURCE_DIR="${PROJECT_SOURCE_DIR_ESCAPED}")

target_include_directories(threepp_bib
        PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}/include
        ${CMAKE_CURRENT_SOURCE_DIR}/src
        PRIVATE
        ${bullet_SOURCE_DIR}/src
)
target_link_libraries(threepp_bib
        PUBLIC
        threepp::threepp
        BulletDynamics
        BulletCollision
        LinearMath
)

# --- Tests ---
enable_testing()
add_subdirectory(tests)
