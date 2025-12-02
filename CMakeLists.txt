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
        GIT_TAG 619cdaacc2e7dc6ea709d8c7f482e2994af7349d
)
FetchContent_MakeAvailable(threepp)

# Catch2
FetchContent_Declare(
        Catch2
        GIT_REPOSITORY https://github.com/catchorg/Catch2.git
        GIT_TAG v3.4.0
)
FetchContent_MakeAvailable(Catch2)

# Bullet Physics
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

# Executable
add_executable(threepp_bib
        apps/main.cpp
        src/App.cpp
        src/InputHandler.cpp
        src/EngineAudio.cpp
        src/scene/Lights.cpp
        src/scene/TerrainStreamer.cpp
        src/scene/RoadGenerator.cpp
        src/scene/PropPlacer.cpp
        src/scene/WheelAnimator.cpp
        src/scene/Sky.cpp
        src/scene/CameraController.cpp
        src/game/CarBuilder.cpp
        src/game/PowerupManager.cpp
        src/game/LineFollowerMode.cpp
        src/game/CoinManager.cpp
        src/game/HUDManager.cpp
        src/game/sensors/Sensors.cpp
        src/physics/PhysicsWorld.cpp
)

# Make project source dir available at runtime for asset lookup
string(REPLACE "\\" "/" PROJECT_SOURCE_DIR_ESCAPED "${CMAKE_SOURCE_DIR}")
set_property(TARGET threepp_bib PROPERTY VS_DEBUGGER_WORKING_DIRECTORY ${CMAKE_SOURCE_DIR})
set_property(TARGET threepp_bib PROPERTY RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
target_compile_definitions(threepp_bib PRIVATE PROJECT_SOURCE_DIR="${PROJECT_SOURCE_DIR_ESCAPED}")

# Copy assets to build directory for runtime access (needed for CI and out-of-source builds)
add_custom_command(TARGET threepp_bib POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_directory
        ${CMAKE_SOURCE_DIR}/assets
        ${CMAKE_BINARY_DIR}/assets
        COMMENT "Copying assets to build directory"
)

# threepp/bullet includes
target_include_directories(threepp_bib
        PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}/include
        ${CMAKE_CURRENT_SOURCE_DIR}/src
        PRIVATE
        ${bullet_SOURCE_DIR}/src
        ${CMAKE_BINARY_DIR}/_deps/threepp-src/src/external
        ${CMAKE_BINARY_DIR}/_deps/threepp-src/src/external/glfw/include
)

# Link core libs
target_link_libraries(threepp_bib
        PUBLIC
        threepp::threepp
        BulletDynamics
        BulletCollision
        LinearMath
)

if (WIN32)
    # Windows uses opengl32
    target_link_libraries(threepp_bib PUBLIC opengl32)
else()
    # On non-Windows, threepp::threepp should already pull correct OpenGL/GLFW
    # If a platform needs explicit OpenGL, it can be added here.
endif()

# Tests
enable_testing()
add_subdirectory(tests)
