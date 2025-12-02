# ============================================================================
# Test Executable Configuration
# ============================================================================

# Discover all test files automatically
file(GLOB TEST_SOURCES "*.cpp")

# Game sources required for testing (mirrors main executable)
set(GAME_SOURCES
    # Core Application
    ../src/App.cpp
    ../src/InputHandler.cpp
    ../src/EngineAudio.cpp

    # Scene Management
    ../src/scene/Lights.cpp
    ../src/scene/TerrainStreamer.cpp
    ../src/scene/RoadGenerator.cpp
    ../src/scene/PropPlacer.cpp
    ../src/scene/WheelAnimator.cpp
    ../src/scene/Sky.cpp
    ../src/scene/CameraController.cpp

    # Game Logic
    ../src/game/CarBuilder.cpp
    ../src/game/PowerupManager.cpp
    ../src/game/LineFollowerMode.cpp
    ../src/game/CoinManager.cpp
    ../src/game/HUDManager.cpp

    # Physics
    ../src/physics/PhysicsWorld.cpp
)

# ============================================================================
# Test Executable
# ============================================================================
add_executable(bil_simulator_tests ${TEST_SOURCES} ${GAME_SOURCES})

# Output directory
set_target_properties(bil_simulator_tests PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
)

# ============================================================================
# Include Directories
# ============================================================================
target_include_directories(bil_simulator_tests
    PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}/../include
        ${CMAKE_CURRENT_SOURCE_DIR}/../src
    PRIVATE
        ${bullet_SOURCE_DIR}/src
)

# ============================================================================
# Link Libraries
# ============================================================================
target_link_libraries(bil_simulator_tests
    PRIVATE
        Catch2::Catch2WithMain
        threepp::threepp
        BulletDynamics
        BulletCollision
        LinearMath
)

# Platform-specific libraries
if(WIN32)
    target_link_libraries(bil_simulator_tests PRIVATE opengl32)
elseif(APPLE)
    # macOS: threepp handles OpenGL framework linking
elseif(UNIX)
    # Linux: threepp handles OpenGL/GLFW linking
endif()

# ============================================================================
# Test Configuration
# ============================================================================

# Make PROJECT_SOURCE_DIR available at runtime for asset loading
target_compile_definitions(bil_simulator_tests PRIVATE
    PROJECT_SOURCE_DIR="${CMAKE_SOURCE_DIR}"
)

# Copy assets to build directory (required for tests to access game assets)
add_custom_command(TARGET bil_simulator_tests POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_directory
        ${CMAKE_SOURCE_DIR}/assets
        ${CMAKE_BINARY_DIR}/assets
    COMMENT "Copying asset files for tests..."
)

# Register test suite with CTest
add_test(NAME AllTests COMMAND bil_simulator_tests)
