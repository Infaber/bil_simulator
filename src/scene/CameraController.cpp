#include "scene/CameraController.hpp"
#include <cmath>
#include <algorithm>

using namespace threepp;

void CameraController::setMode(CameraMode m) {
    mode_ = m;
    if (!camera_) return;
    camera_->fov = (m==CameraMode::ThirdPersonBack ? thirdFov_ : m==CameraMode::ThirdPersonFront ? frontFov_ : fpFov_);
    camera_->updateProjectionMatrix();
}

void CameraController::cycleMode() {
    mode_ = (mode_==CameraMode::ThirdPersonBack ? CameraMode::ThirdPersonFront :
             mode_==CameraMode::ThirdPersonFront ? CameraMode::FirstPerson : CameraMode::ThirdPersonBack);
    setMode(mode_);
}

void CameraController::togglePerspective() {
    useAlt_ = !useAlt_;
    if (useAlt_) { thirdDistance_=altDistance_; thirdHeight_=altHeight_; thirdFov_=altFov_; }
    else { thirdDistance_=distance_; thirdHeight_=height_; thirdFov_=defaultFov_; }
    setMode(mode_);
}

void CameraController::update(float dt) const {
    if (!camera_ || !target_) return;

    const float yaw = target_->rotation.y, s = std::sin(yaw), c = std::cos(yaw);
    const Vector3 forward(s,0.f,c), right(c,0.f,-s), up(0.f,1.f,0.f);

    Vector3 desired, lookTarget = target_->position;
    bool axisSmooth = true;

    switch (mode_) {
        case CameraMode::ThirdPersonBack:
            desired = target_->position + Vector3(0.f,thirdHeight_,0.f) + Vector3(forward.x*-thirdDistance_,0.f,forward.z*-thirdDistance_);
            lookTarget += Vector3(0.f,1.5f,0.f); break;
        case CameraMode::ThirdPersonFront:
            desired = target_->position + Vector3(0.f,frontHeight_,0.f) + Vector3(forward.x*frontDistance_,0.f,forward.z*frontDistance_); break;
        case CameraMode::FirstPerson:
            desired = target_->position + Vector3(0.f,fpHeight_,0.f) + Vector3(right.x*fpForward_,0.f,right.z*fpForward_); break;
    }

    if (axisSmooth) {
        const Vector3 curr = camera_->position, delta = desired - curr;
        const float dF = delta.dot(forward), dLat = delta.dot(right), dUp = delta.dot(up), a = std::clamp(speed_*dt,0.f,1.f);
        const Vector3 step = Vector3(forward.x*dF,0.f,forward.z*dF) + Vector3(right.x*(dLat*a),0.f,right.z*(dLat*a)) + Vector3(0.f,dUp*a,0.f);
        const Vector3 next = curr + step; camera_->position.set(next.x,next.y,next.z); camera_->lookAt(lookTarget);
    } else {
        camera_->position.set(desired.x,desired.y,desired.z);
        camera_->lookAt(desired + Vector3(forward.x*10.f,0.f,forward.z*10.f));
    }
}

