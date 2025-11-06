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
        src/scene/TerrainStreamer.cpp
        src/scene/RoadGenerator.cpp
        src/scene/PropPlacer.cpp
        src/scene/WheelAnimator.cpp
        src/scene/Sky.cpp
        src/game/CarCatalog.cpp
        src/game/CarBuilder.cpp
        src/game/PowerupManager.cpp
        src/game/LineFollowerMode.cpp
        src/physics/PhysicsWorld.cpp
)

# Make project source dir available at runtime for asset lookup
string(REPLACE "\\" "/" PROJECT_SOURCE_DIR_ESCAPED "${CMAKE_SOURCE_DIR}")
set_property(TARGET threepp_bib PROPERTY VS_DEBUGGER_WORKING_DIRECTORY ${CMAKE_SOURCE_DIR})
target_compile_definitions(threepp_bib PRIVATE PROJECT_SOURCE_DIR="${PROJECT_SOURCE_DIR_ESCAPED}")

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
        opengl32  # Windows OpenGL library for glGetIntegerv, glReadPixels, etc.
)

# --- OpenCV from GitHub (FetchContent) ---
set(BUILD_LIST core,imgproc,imgcodecs CACHE STRING "" FORCE)
set(BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
set(BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(BUILD_DOCS OFF CACHE BOOL "" FORCE)
set(BUILD_PERF_TESTS OFF CACHE BOOL "" FORCE)
set(BUILD_opencv_apps OFF CACHE BOOL "" FORCE)
set(WITH_QT OFF CACHE BOOL "" FORCE)
set(WITH_GTK OFF CACHE BOOL "" FORCE)
set(WITH_FFMPEG OFF CACHE BOOL "" FORCE)
set(WITH_IPP OFF CACHE BOOL "" FORCE)
set(WITH_OPENCL OFF CACHE BOOL "" FORCE)
set(WITH_CUDA OFF CACHE BOOL "" FORCE)
set(WITH_OPENMP OFF CACHE BOOL "" FORCE)
# Build static OpenCV libs but with dynamic MSVC runtime to match the app (/MDd in Debug)
set(BUILD_SHARED_LIBS OFF CACHE BOOL "" FORCE)
set(BUILD_WITH_STATIC_CRT OFF CACHE BOOL "" FORCE)

FetchContent_Declare(
        opencv
        GIT_REPOSITORY https://github.com/opencv/opencv.git
        GIT_TAG 4.10.0
        GIT_SHALLOW TRUE
)
FetchContent_MakeAvailable(opencv)

# Link against the built OpenCV targets and expose a define for guarded code paths
target_compile_definitions(threepp_bib PRIVATE HAVE_OPENCV=1)
# Prefer namespaced targets when available; fall back to plain targets otherwise
if(TARGET opencv_core)
    target_link_libraries(threepp_bib PRIVATE opencv_core opencv_imgproc opencv_imgcodecs)
    add_dependencies(threepp_bib opencv_core opencv_imgproc opencv_imgcodecs)
elseif(TARGET OpenCV::opencv_core)
    target_link_libraries(threepp_bib PRIVATE OpenCV::opencv_core OpenCV::opencv_imgproc OpenCV::opencv_imgcodecs)
    add_dependencies(threepp_bib OpenCV::opencv_core OpenCV::opencv_imgproc OpenCV::opencv_imgcodecs)
else()
    message(FATAL_ERROR "OpenCV targets not found after FetchContent build")
endif()
# Add OpenCV include directories explicitly for headers generated in the build tree
if(DEFINED opencv_SOURCE_DIR AND DEFINED opencv_BINARY_DIR)
    target_include_directories(threepp_bib PRIVATE
        ${opencv_SOURCE_DIR}/include
        ${opencv_SOURCE_DIR}/modules/core/include
        ${opencv_SOURCE_DIR}/modules/imgproc/include
        ${opencv_SOURCE_DIR}/modules/imgcodecs/include
        ${opencv_BINARY_DIR}
        ${CMAKE_BINARY_DIR}  # For opencv_modules.hpp generated in root build dir
    )
endif()

# --- Tests ---
enable_testing()
add_subdirectory(tests)
