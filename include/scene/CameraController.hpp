#pragma once

#include <threepp/threepp.hpp>
#include <memory>
#include <cmath>
#include <algorithm>

class CameraController {
public:
    enum class CameraMode { ThirdPersonBack, ThirdPersonFront, FirstPerson };
    std::shared_ptr<threepp::PerspectiveCamera> camera_;
    std::shared_ptr<threepp::Object3D> target_;
    float distance_; float height_; float speed_; // base follow params
    float altDistance_ = 10.f, altHeight_ = 4.f, defaultFov_ = 60.f, altFov_ = 80.f;
    explicit CameraController(std::shared_ptr<threepp::PerspectiveCamera> camera,
                              std::shared_ptr<threepp::Object3D> target,
                              float distance = 10.f, float height = 5.f, float followSpeed = 3.f)
        : camera_(std::move(camera)), target_(std::move(target)), distance_(distance), height_(height), speed_(followSpeed), thirdDistance_(distance), thirdHeight_(height) {}
    void setTarget(std::shared_ptr<threepp::Object3D> target){ target_ = std::move(target);}
    void update(float dt) const {
        if (!camera_ || !target_) return;
        const float yaw = target_->rotation.y; const float s = std::sin(yaw); const float c = std::cos(yaw);
        const threepp::Vector3 forward(s,0.f,c), right(c,0.f,-s), up(0.f,1.f,0.f);
        threepp::Vector3 desired; threepp::Vector3 lookTarget = target_->position; bool axisSmooth = true;
        switch (mode_) {
            case CameraMode::ThirdPersonBack:
                desired = target_->position + threepp::Vector3(0.f, thirdHeight_,0.f) + threepp::Vector3(forward.x*-thirdDistance_,0.f,forward.z*-thirdDistance_);
                lookTarget += threepp::Vector3(0.f,1.5f,0.f); break;
            case CameraMode::ThirdPersonFront:
                desired = target_->position + threepp::Vector3(0.f, frontHeight_,0.f) + threepp::Vector3(forward.x*frontDistance_,0.f,forward.z*frontDistance_); break;
            case CameraMode::FirstPerson:
                desired = target_->position + threepp::Vector3(0.f, fpHeight_,0.f) + threepp::Vector3(right.x*fpForward_,0.f,right.z*fpForward_); axisSmooth = true; break;
        }
        if (axisSmooth){
            const threepp::Vector3 curr = camera_->position; const threepp::Vector3 delta = desired - curr;
            const float dF = delta.dot(forward), dLat = delta.dot(right), dUp = delta.dot(up), a = std::clamp(speed_*dt,0.f,1.f);
            const threepp::Vector3 step = threepp::Vector3(forward.x*dF,0.f,forward.z*dF) + threepp::Vector3(right.x*(dLat*a),0.f,right.z*(dLat*a)) + threepp::Vector3(0.f,dUp*a,0.f);
            const threepp::Vector3 next = curr + step; camera_->position.set(next.x,next.y,next.z); camera_->lookAt(lookTarget);
        } else {
            camera_->position.set(desired.x,desired.y,desired.z); camera_->lookAt(desired + threepp::Vector3(forward.x*10.f,0.f,forward.z*10.f));
        }
    }
    void setParams(float d,float h,float s){ distance_=d; height_=h; speed_=s; thirdDistance_=d; thirdHeight_=h; }
    void cycleMode(){ mode_ = (mode_==CameraMode::ThirdPersonBack?CameraMode::ThirdPersonFront: mode_==CameraMode::ThirdPersonFront?CameraMode::FirstPerson:CameraMode::ThirdPersonBack); setMode(mode_); }
    void setMode(CameraMode m){ mode_=m; if(!camera_) return; camera_->fov = (m==CameraMode::ThirdPersonBack? thirdFov_: m==CameraMode::ThirdPersonFront? frontFov_: fpFov_); camera_->updateProjectionMatrix(); }
    void togglePerspective(){ useAlt_ = !useAlt_; if(useAlt_){ thirdDistance_=altDistance_; thirdHeight_=altHeight_; thirdFov_=altFov_; } else { thirdDistance_=distance_; thirdHeight_=height_; thirdFov_=defaultFov_; } setMode(mode_); }
    float thirdDistance_ = 9.f; float thirdHeight_ = -3.f; float thirdFov_ = 60.f;
    float frontDistance_ = 7.f; float frontHeight_ = 4.2f; float frontFov_ = 60.f;
    float fpHeight_ = 3.5f; float fpForward_ = 8.0f; float fpFov_ = 60.f;
private: bool useAlt_{false}; mutable CameraMode mode_{CameraMode::ThirdPersonBack};};
