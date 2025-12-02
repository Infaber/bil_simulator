/**
 * Camera Controller, multiple camera perspectives
 *
 * Manages camera positioning and modes for different viewing angles.
 * Smoothly interpolates between positions for cinematic feel.
 *
 * Modes:
 * ThirdPersonBack: Standard chase camera
 * ThirdPersonFront: Reverse view
 * FirstPerson: Hood camera
 * CinematicWheelSide: Side wheel view for victory
 * CinematicFrontFacing: Stationary camera watching car approach
 */

#pragma once
#include <threepp/threepp.hpp>
#include <memory>
#include <cmath>
#include <algorithm>

class CameraController {
public:
    // Available camera perspectives
    enum class CameraMode { ThirdPersonBack, ThirdPersonFront, FirstPerson, CinematicWheelSide, CinematicFrontFacing };

    CameraController(std::shared_ptr<threepp::PerspectiveCamera> cam, std::shared_ptr<threepp::Object3D> target,
                     float dist = 10.f, float h = 5.f, float speed = 3.f)
        : camera_(std::move(cam)), target_(std::move(target)), distance_(dist), height_(h), speed_(speed),
          thirdDistance_(dist), thirdHeight_(h) {}

    void setTarget(std::shared_ptr<threepp::Object3D> t) { target_ = std::move(t); }
    void setParams(float d, float h, float s) { distance_=d; height_=h; speed_=s; thirdDistance_=d; thirdHeight_=h; }
    void setMode(CameraMode m) const;
    void cycleMode();          // Switch to next camera mode
    void togglePerspective();  // Toggle between close/far views
    void update(float dt) const;  // Smooth camera movement each frame

    std::shared_ptr<threepp::PerspectiveCamera> camera_;
    std::shared_ptr<threepp::Object3D> target_;  // Car to follow

    // Current camera parameters
    float distance_, height_, speed_;

    // Alternative view parameters
    float altDistance_{10.f}, altHeight_{4.f}, defaultFov_{60.f}, altFov_{80.f};

    // Per-mode camera settings
    float thirdDistance_{9.f}, thirdHeight_{-3.f}, thirdFov_{60.f};      // Chase cam
    float frontDistance_{7.f}, frontHeight_{4.2f}, frontFov_{60.f};      // Front view
    float fpHeight_{3.5f}, fpForward_{8.f}, fpFov_{60.f};               // First person

    // Cinematic mode (for victory sequence)
    float wheelSideOffset_{2.f}, wheelSideHeight_{0.8f}, wheelForwardLook_{100.f};
    float cinematicFov_{60.f};

    // Front-facing cinematic shot state (camera waits for car to pass)
    mutable threepp::Vector3 lockedPos_;
    mutable bool frontShotActive_{false};
    mutable float frontShotTimer_{0.0f};

private:
    bool useAlt_{};
    mutable CameraMode mode_{CameraMode::ThirdPersonBack};
};
