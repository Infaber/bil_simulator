#pragma once
#include <threepp/threepp.hpp>
#include <memory>
#include <cmath>
#include <algorithm>

class CameraController {
public:
    enum class CameraMode { ThirdPersonBack, ThirdPersonFront, FirstPerson, CinematicWheelSide, CinematicFrontFacing };

    CameraController(std::shared_ptr<threepp::PerspectiveCamera> cam, std::shared_ptr<threepp::Object3D> target,
                     float dist = 10.f, float h = 5.f, float speed = 3.f)
        : camera_(std::move(cam)), target_(std::move(target)), distance_(dist), height_(h), speed_(speed),
          thirdDistance_(dist), thirdHeight_(h) {}

    void setTarget(std::shared_ptr<threepp::Object3D> t) { target_ = std::move(t); }
    void setParams(float d, float h, float s) { distance_=d; height_=h; speed_=s; thirdDistance_=d; thirdHeight_=h; }
    void setMode(CameraMode m) const;
    void cycleMode();
    void togglePerspective();
    void update(float dt) const;

    std::shared_ptr<threepp::PerspectiveCamera> camera_;
    std::shared_ptr<threepp::Object3D> target_;
    float distance_, height_, speed_;
    float altDistance_{10.f}, altHeight_{4.f}, defaultFov_{60.f}, altFov_{80.f};
    float thirdDistance_{9.f}, thirdHeight_{-3.f}, thirdFov_{60.f};
    float frontDistance_{7.f}, frontHeight_{4.2f}, frontFov_{60.f};
    float fpHeight_{3.5f}, fpForward_{8.f}, fpFov_{60.f};

    // Cinematic parameters
    float wheelSideOffset_{2.f}, wheelSideHeight_{0.8f}, wheelForwardLook_{100.f};
    float cinematicFov_{60.f};

    // Front-facing cinematic shot state
    mutable threepp::Vector3 lockedPos_;
    mutable bool frontShotActive_{false};
    mutable float frontShotTimer_{0.0f};

private:
    bool useAlt_{};
    mutable CameraMode mode_{CameraMode::ThirdPersonBack};
};
