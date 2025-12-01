#pragma once
#include "Car.hpp"
#include <threepp/threepp.hpp>
#include <vector>

class WheelAnimator {
public:
    struct WheelRef { threepp::Object3D* pivot{}; threepp::Vector3 axisLocal{1,0,0}; float radius{0.35f}, rot{}; };

    void setWheels(const std::vector<std::tuple<threepp::Object3D*, threepp::Vector3, float>>& wheelData);
    void update(const threepp::Vector3& carPos, float carYaw, const CarInput& input, float dt);
    [[nodiscard]] size_t wheelCount() const { return wheels_.size(); }

private:
    std::vector<WheelRef> wheels_;
    threepp::Vector3 lastCarPos_{};
    float wheelSpinScale_{6.f};
};
