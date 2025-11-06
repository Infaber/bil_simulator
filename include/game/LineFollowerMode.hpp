#pragma once

#include <threepp/threepp.hpp>
#include <memory>

#ifdef HAVE_OPENCV
#include <opencv2/core.hpp>
#endif

// LineFollowerMode
// ----------------
// Uses computer vision (OpenCV) to detect lane markings and automatically
// steer the car to follow the road centerline.
//
// Features:
//   - Edge detection and lane line extraction
//   - Calculates steering angle based on lane position
//   - Returns autonomous driving inputs
//
// Usage:
//   1. Create with camera and renderer references
//   2. Call update() each frame to get autonomous driving inputs
//   3. Enable/disable as needed
class LineFollowerMode {
public:
    struct DriveInput {
        float steer{0.0f};      // -1.0 to 1.0
        float throttle{0.0f};   // 0.0 to 1.0
        float brake{0.0f};      // 0.0 to 1.0
        bool valid{false};      // Whether lane detection succeeded
    };

    LineFollowerMode(
        std::shared_ptr<threepp::PerspectiveCamera> camera,
        threepp::GLRenderer& renderer
    );

    // Update and compute autonomous driving inputs
    DriveInput update();

    // Enable/disable autonomous mode
    void setEnabled(bool enabled) {
        if (enabled != enabled_) {
            // Reset steering smoothing when toggling mode
            previousSteer_ = 0.0f;
        }
        enabled_ = enabled;
    }
    bool isEnabled() const { return enabled_; }

    // Configuration
    void setTargetSpeed(float speed) { targetSpeed_ = speed; }
    void setSteeringGain(float gain) { steeringGain_ = gain; }

private:
    std::shared_ptr<threepp::PerspectiveCamera> camera_;
    threepp::GLRenderer& renderer_;

    bool enabled_{false};
    float targetSpeed_{20.0f};
    float steeringGain_{1.5f};

    // Frame dimensions (updated on capture)
    int frameWidth_{640};
    int frameHeight_{480};

    // Steering smoothing
    float previousSteer_{0.0f};
    float smoothingFactor_{0.5f};  // 0 = no smoothing, 1 = instant response

#ifdef HAVE_OPENCV
    // Capture a reduced ROI of the framebuffer (lower half, central 80%) and downscale for speed
    cv::Mat captureFrame();

    // Full pipeline
    DriveInput detectLaneAndCompute(const cv::Mat& frameBgr);

    // Image processing steps
    cv::Mat preprocessImage(const cv::Mat& frameBgr); // returns enhanced grayscale
    cv::Mat detectEdges(const cv::Mat& gray);
    cv::Mat applyROI(const cv::Mat& edges);

    // Legacy (kept for fallback)
    std::pair<cv::Vec4i, cv::Vec4i> detectLaneLines(const cv::Mat& roiEdges);
    float computeSteeringAngle(const cv::Vec4i& centerLine, const cv::Vec4i& /*unused*/);

    // New centroid-based detection: compute normalized offset from binary mask
    // Returns NaN if not enough signal
    float computeOffsetFromMask(const cv::Mat& whiteMask, float* outCenterX = nullptr, float* outImageCenterX = nullptr);
#endif
};
