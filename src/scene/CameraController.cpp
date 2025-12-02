#include "scene/CameraController.hpp"
#include <cmath>
#include <algorithm>

using namespace threepp;

void CameraController::setMode(CameraMode m) const {
    mode_ = m;
    if (!camera_) return;
    // Adjust field of view based on camera mode for different perspectives
    switch (m) {
        case CameraMode::ThirdPersonBack: camera_->fov = thirdFov_; break;
        case CameraMode::ThirdPersonFront: camera_->fov = frontFov_; break;
        case CameraMode::FirstPerson: camera_->fov = fpFov_; break;
        case CameraMode::CinematicWheelSide:
        case CameraMode::CinematicFrontFacing: camera_->fov = cinematicFov_; break;
    }
    camera_->updateProjectionMatrix();
}

void CameraController::cycleMode() {
    // Cycle through Third Back -> Third Front -> First Person
    mode_ = (mode_==CameraMode::ThirdPersonBack ? CameraMode::ThirdPersonFront :
             mode_==CameraMode::ThirdPersonFront ? CameraMode::FirstPerson :
             CameraMode::ThirdPersonBack);
    setMode(mode_);
}

void CameraController::togglePerspective() {
    // Switch between normal and alternative camera parameters
    useAlt_ = !useAlt_;
    if (useAlt_) { thirdDistance_=altDistance_; thirdHeight_=altHeight_; thirdFov_=altFov_; }
    else { thirdDistance_=distance_; thirdHeight_=height_; thirdFov_=defaultFov_; }
    setMode(mode_);
}

void CameraController::update(float dt) const {
    if (!camera_ || !target_) return;

    // Calculate car's forward, right, and up vectors from its yaw rotation
    const float yaw = target_->rotation.y, s = std::sin(yaw), c = std::cos(yaw);
    const Vector3 forward(s,0.f,c), right(c,0.f,-s), up(0.f,1.f,0.f);

    Vector3 desired, lookTarget = target_->position;
    bool axisSmooth = true;  // Whether to smooth camera movement along car's axes

    switch (mode_) {
        case CameraMode::ThirdPersonBack:
            // Behind and above the car
            desired = target_->position + Vector3(0.f,thirdHeight_,0.f) + Vector3(forward.x*-thirdDistance_,0.f,forward.z*-thirdDistance_);
            lookTarget += Vector3(0.f,1.5f,0.f); break;
        case CameraMode::ThirdPersonFront:
            // In front of the car (reverse view)
            desired = target_->position + Vector3(0.f,frontHeight_,0.f) + Vector3(forward.x*frontDistance_,0.f,forward.z*frontDistance_); break;
        case CameraMode::FirstPerson:
            // Inside car cockpit view
            desired = target_->position + Vector3(0.f,fpHeight_,0.f) + Vector3(right.x*fpForward_,0.f,right.z*fpForward_); break;
        case CameraMode::CinematicWheelSide: {
            // Static shot beside front wheel, angled inward
            desired = target_->position + Vector3(right.x*wheelSideOffset_, wheelSideHeight_, right.z*wheelSideOffset_);
            lookTarget = target_->position + Vector3(forward.x*wheelForwardLook_, 0.5f, forward.z*wheelForwardLook_);
            axisSmooth = false;  // Direct placement for steady cinematic shot
            break; }
        case CameraMode::CinematicFrontFacing: {
            if (!frontShotActive_) {
                // Place camera far ahead of car, looking back at it
                lockedPos_ = target_->position + Vector3(forward.x * 35.0f, 1.0f, forward.z * 35.0f);
                frontShotActive_ = true;
                frontShotTimer_ = 0.0f;
            }
            desired = lockedPos_;  // Camera stays fixed in world space
            lookTarget = target_->position;  // Always look at moving car
            axisSmooth = false;
            break; }
    }

    if (axisSmooth) {
        // Smooth camera movement along car's local axes (prevents jarring rotation)
        const Vector3 curr = camera_->position, delta = desired - curr;
        const float dF = delta.dot(forward), dLat = delta.dot(right), dUp = delta.dot(up), a = std::clamp(speed_*dt,0.f,1.f);
        const Vector3 step = Vector3(forward.x*dF,0.f,forward.z*dF) + Vector3(right.x*(dLat*a),0.f,right.z*(dLat*a)) + Vector3(0.f,dUp*a,0.f);
        const Vector3 next = curr + step; camera_->position.set(next.x,next.y,next.z); camera_->lookAt(lookTarget);
    } else {
        // Direct positioning (no smoothing) for cinematic shots
        camera_->position.set(desired.x,desired.y,desired.z);
        camera_->lookAt(lookTarget);
    }

    // End front-facing shot when car passes camera or timeout
    if (mode_ == CameraMode::CinematicFrontFacing) {
        frontShotTimer_ += dt;
        Vector3 toCar = target_->position - lockedPos_;
        Vector3 camForward(toCar.x, toCar.y, toCar.z);
        camForward.normalize();
        // Check if car is now behind camera (dot product negative) or shot timed out
        if (toCar.dot(camForward) < 0 || frontShotTimer_ > 3.0f) {
            frontShotActive_ = false;
            mode_ = CameraMode::ThirdPersonBack;  // Return to normal view
            setMode(mode_);
        }
    }
}
