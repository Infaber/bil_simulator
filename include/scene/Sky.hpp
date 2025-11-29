#pragma once
#include <memory>
#include <string>

namespace threepp { class Scene; class Mesh; class Camera; class ShaderMaterial; }

class Sky {
public:
    explicit Sky(std::shared_ptr<threepp::Scene> scene);
    ~Sky();

    void init(const std::string& path="");

    void update(const std::shared_ptr<threepp::Camera>& camera);

    float timeOfDay = 0.f;
    float dayLength = 300.f;

private:
    std::shared_ptr<threepp::Scene> scene_;
    std::shared_ptr<threepp::Mesh> dome_;
    std::shared_ptr<threepp::ShaderMaterial> mat_;
};
