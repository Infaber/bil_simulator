#pragma once
#include <memory>
#include <string>

namespace threepp { class Scene; class Mesh; class Camera; }

// SkyDome: large textured sphere that follows the camera
class Sky {
public:
    explicit Sky(std::shared_ptr<threepp::Scene> scene);
    ~Sky();

    // Initialize with texture path; if missing, falls back to solid color
    void init(const std::string& texturePath);

    // Position the dome at the camera so it's always around the viewer
    void update(const std::shared_ptr<threepp::Camera>& camera);

    // Toggle visibility
    void setVisible(bool v);

private:
    std::shared_ptr<threepp::Scene> scene_;
    std::shared_ptr<threepp::Mesh> dome_;
};
