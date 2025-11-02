#pragma once
#include <memory>
#include <string>

namespace threepp { class Scene; class Mesh; class Camera; }

// Sky
// ---
// Sky dome that creates an infinite-distance background effect.
// Implemented as a large inverted sphere that follows the camera.
//
// Features:
//   - Texture-mapped sky (with solid color fallback)
//   - Always centered on camera (infinite distance illusion)
//   - Rendered inside-out (back face culling)
//   - Does not write to depth buffer
//
// Usage:
//   1. Create with scene reference
//   2. Call init() with sky texture path
//   3. Call update() each frame with camera
class Sky {
public:
    explicit Sky(std::shared_ptr<threepp::Scene> scene);
    ~Sky();

    /// Initialize sky dome with texture
    /// @param texturePath Path to sky texture (fallback to sky blue if missing)
    void init(const std::string& texturePath);

    /// Update sky position to follow camera
    /// @param camera Current camera (dome centers on its position)
    void update(const std::shared_ptr<threepp::Camera>& camera);

    /// Toggle sky visibility
    /// @param visible True to show, false to hide
    void setVisible(bool visible);

private:
    std::shared_ptr<threepp::Scene> scene_;
    std::shared_ptr<threepp::Mesh> dome_;
};
