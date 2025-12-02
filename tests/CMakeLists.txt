file(GLOB TEST_SOURCES "*.cpp")

# Core game sources needed to construct App
set(GAME_SOURCES
    ../src/App.cpp
    ../src/InputHandler.cpp
    ../src/EngineAudio.cpp
    ../src/scene/Lights.cpp
    ../src/scene/TerrainStreamer.cpp
    ../src/scene/RoadGenerator.cpp
    ../src/scene/PropPlacer.cpp
    ../src/scene/WheelAnimator.cpp
    ../src/scene/Sky.cpp
    ../src/scene/CameraController.cpp
    ../src/game/CarBuilder.cpp
    ../src/game/PowerupManager.cpp
    ../src/game/LineFollowerMode.cpp
    ../src/game/CoinManager.cpp
    ../src/game/HUDManager.cpp
    ../src/physics/PhysicsWorld.cpp
)

add_executable(bil_simulator_tests ${TEST_SOURCES} ${GAME_SOURCES})

target_include_directories(bil_simulator_tests
    PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}/../include
        ${CMAKE_CURRENT_SOURCE_DIR}/../src
        ${bullet_SOURCE_DIR}/src
        ${CMAKE_BINARY_DIR}/_deps/threepp-src/src/external
        ${CMAKE_BINARY_DIR}/_deps/threepp-src/src/external/glfw/include
)

# Mirror libraries from main executable
target_link_libraries(bil_simulator_tests PRIVATE Catch2::Catch2WithMain threepp::threepp BulletDynamics BulletCollision LinearMath)

if (WIN32)
    target_link_libraries(bil_simulator_tests PRIVATE opengl32)
endif()

# Provide PROJECT_SOURCE_DIR define for asset loading in tests
string(REPLACE "\\" "/" PROJECT_SOURCE_DIR_ESCAPED "${CMAKE_SOURCE_DIR}")
target_compile_definitions(bil_simulator_tests PRIVATE PROJECT_SOURCE_DIR="${PROJECT_SOURCE_DIR_ESCAPED}")

# Copy assets to build directory for test access (needed for CI)
add_custom_command(TARGET bil_simulator_tests POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_directory
        ${CMAKE_SOURCE_DIR}/assets
        ${CMAKE_BINARY_DIR}/assets
        COMMENT "Copying assets to build directory for tests"
)

add_test(NAME AllTests COMMAND bil_simulator_tests)
