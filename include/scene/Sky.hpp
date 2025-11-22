#pragma once
#include <memory>
#include <string>

namespace threepp { class Scene; class Mesh; class Camera; class ShaderMaterial; }

// Sky
// ---
// Shader-based sky dome (atmospheric scattering) rendered as an inverted sphere
// that follows the camera. No textures required.
class Sky {
public:
    explicit Sky(std::shared_ptr<threepp::Scene> scene);
    ~Sky();

    // Initialize shader sky (texture path ignored)
    void init(const std::string& /*texturePath*/ = "");

    // Update dome position and sun direction uniform from scene light
    void update(const std::shared_ptr<threepp::Camera>& camera);

    void setVisible(bool visible);

private:
    std::shared_ptr<threepp::Scene> scene_;
    std::shared_ptr<threepp::Mesh> dome_;
    std::shared_ptr<threepp::ShaderMaterial> mat_;
};
