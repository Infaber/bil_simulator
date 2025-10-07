#pragma once

#include "Car.hpp"
#include "threepp/threepp.hpp"

class App : public threepp::KeyListener { // 👈 legg til dette
public:
    App();
    void run();

    // --- fra KeyListener ---
    void onKeyPressed(threepp::KeyEvent event) override;
    void onKeyReleased(threepp::KeyEvent event) override;

private:
    threepp::Canvas canvas_;
    threepp::GLRenderer renderer_;
    std::shared_ptr<threepp::Scene> scene_;
    std::shared_ptr<threepp::PerspectiveCamera> camera_;
    std::shared_ptr<threepp::Mesh> carMesh_;

    Car car_;
    CarInput input_;

    void update(float dt);
    void setupScene();
};
