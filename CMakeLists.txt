cmake_minimum_required(VERSION 3.16)
project(bil_simulator VERSION 1.0.0 LANGUAGES CXX)

# ============================================================================
# Project Configuration
# ============================================================================
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

include(FetchContent)

# ============================================================================
# External Dependencies
# ============================================================================

# threepp - 3D Graphics Engine
set(THREEPP_BUILD_TESTS OFF CACHE BOOL "Disable threepp tests")
set(THREEPP_BUILD_EXAMPLES OFF CACHE BOOL "Disable threepp examples")
FetchContent_Declare(
    threepp
    GIT_REPOSITORY https://github.com/markaren/threepp.git
    GIT_TAG 619cdaacc2e7dc6ea709d8c7f482e2994af7349d
)

# Catch2 - Testing Framework
FetchContent_Declare(
    Catch2
    GIT_REPOSITORY https://github.com/catchorg/Catch2.git
    GIT_TAG v3.4.0
)

# Bullet Physics - Physics Engine
set(BULLET_BUILD_TESTS OFF CACHE BOOL "Disable Bullet tests" FORCE)
set(BULLET_BUILD_EXAMPLES OFF CACHE BOOL "Disable Bullet examples" FORCE)
set(BULLET_BUILD_BULLET2_DEMOS OFF CACHE BOOL "Disable Bullet2 demos" FORCE)
set(BULLET_BUILD_CPU_DEMOS OFF CACHE BOOL "Disable CPU demos" FORCE)
set(BULLET_BUILD_OPENGL3_DEMOS OFF CACHE BOOL "Disable OpenGL3 demos" FORCE)
FetchContent_Declare(
    bullet
    GIT_REPOSITORY https://github.com/bulletphysics/bullet3.git
    GIT_TAG master
    GIT_SHALLOW TRUE
)

# Make all dependencies available
FetchContent_MakeAvailable(threepp Catch2 bullet)

# ============================================================================
# Main Executable
# ============================================================================
add_executable(threepp_bib
    # Entry Point
    apps/main.cpp

    # Core Application
    src/App.cpp
    src/InputHandler.cpp
    src/EngineAudio.cpp

    # Scene Management
    src/scene/Lights.cpp
    src/scene/TerrainStreamer.cpp
    src/scene/RoadGenerator.cpp
    src/scene/PropPlacer.cpp
    src/scene/WheelAnimator.cpp
    src/scene/Sky.cpp
    src/scene/CameraController.cpp

    # Game Logic
    src/game/CarBuilder.cpp
    src/game/PowerupManager.cpp
    src/game/LineFollowerMode.cpp
    src/game/CoinManager.cpp
    src/game/HUDManager.cpp
    src/game/sensors/Sensors.cpp

    # Physics
    src/physics/PhysicsWorld.cpp
)

# Output directory
set_target_properties(threepp_bib PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
)

# Make PROJECT_SOURCE_DIR available at runtime for asset loading
target_compile_definitions(threepp_bib PRIVATE
    PROJECT_SOURCE_DIR="${CMAKE_SOURCE_DIR}"
)

# Visual Studio debugger working directory
if(MSVC)
    set_property(TARGET threepp_bib PROPERTY
        VS_DEBUGGER_WORKING_DIRECTORY ${CMAKE_SOURCE_DIR}
    )
endif()

# Copy assets to build directory (required for CI and out-of-source builds)
add_custom_command(TARGET threepp_bib POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_directory
        ${CMAKE_SOURCE_DIR}/assets
        ${CMAKE_BINARY_DIR}/assets
    COMMENT "Copying asset files to build directory..."
)

# ============================================================================
# Include Directories
# ============================================================================
target_include_directories(threepp_bib
    PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}/include
        ${CMAKE_CURRENT_SOURCE_DIR}/src
    PRIVATE
        ${bullet_SOURCE_DIR}/src
)

# ============================================================================
# Link Libraries
# ============================================================================
target_link_libraries(threepp_bib
    PUBLIC
        threepp::threepp
        BulletDynamics
        BulletCollision
        LinearMath
)

# Platform-specific libraries
if(WIN32)
    target_link_libraries(threepp_bib PUBLIC opengl32)
elseif(APPLE)
    # macOS: threepp handles OpenGL framework linking
elseif(UNIX)
    # Linux: threepp handles OpenGL/GLFW linking
endif()

# ============================================================================
# Tests
# ============================================================================
enable_testing()
add_subdirectory(tests)
