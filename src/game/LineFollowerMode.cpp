#include "game/LineFollowerMode.hpp"
#include <threepp/threepp.hpp>
#include <GLFW/glfw3.h>
#include <cstdio>
#include <algorithm>

#ifdef HAVE_OPENCV
#include <opencv2/imgproc.hpp>
#include <opencv2/imgcodecs.hpp>
#endif

using namespace threepp;

namespace {
    // flip sign if your steering is inverted
    constexpr float STEER_SIGN = -1.f;
    constexpr float STEER_GAIN = 0.8f;
}

LineFollowerMode::LineFollowerMode(std::shared_ptr<PerspectiveCamera> camera, GLRenderer& renderer)
    : camera_(camera), renderer_(renderer) {}

LineFollowerMode::DriveInput LineFollowerMode::update() {
    DriveInput input{};
    if (!enabled_) {
        input.valid = false;
        return input;
    }

#ifndef HAVE_OPENCV
    input.valid = false;
    return input;
#else
    cv::Mat frame = captureFrame();
    if (frame.empty()) {
        input.valid = false;
        return input;
    }

    // Convert to grayscale and threshold for white pixels
    cv::Mat gray, mask;
    cv::cvtColor(frame, gray, cv::COLOR_RGB2GRAY);
    cv::threshold(gray, mask, 150, 255, cv::THRESH_BINARY);

    // Connect dashed parts
    cv::morphologyEx(mask, mask, cv::MORPH_CLOSE,
                     cv::getStructuringElement(cv::MORPH_RECT, {3, 9}));

    const int H = mask.rows;
    const int W = mask.cols;

    // Only analyze the bottom center of the image
    int roiY = static_cast<int>(H * 0.6);
    int roiH = H - roiY;
    int roiW = static_cast<int>(W * 0.35); // narrower band = ignore sidewalks
    int roiX = (W - roiW) / 2;

    cv::Mat roi = mask(cv::Rect(roiX, roiY, roiW, roiH)).clone();

    // Build a vertical histogram of white pixels
    cv::Mat proj(1, roi.cols, CV_32F, cv::Scalar(0));
    for (int y = 0; y < roi.rows; ++y) {
        for (int x = 0; x < roi.cols; ++x) {
            if (roi.at<uchar>(y, x) > 0)
                proj.at<float>(0, x) += (float)(y + 1); // weight by vertical position
        }
    }

    // find the column with max brightness
    double minVal, maxVal;
    cv::Point minLoc, maxLoc;
    cv::minMaxLoc(proj, &minVal, &maxVal, &minLoc, &maxLoc);
    int cx = maxLoc.x;
    if (maxVal < 1000) { // nothing found
        input.valid = false;
        input.steer = 0;
        input.throttle = 0.2f;
        return input;
    }

    // compute offset (within ROI)
    float imgCenter = roi.cols * 0.5f;
    float offset = (cx - imgCenter) / imgCenter;

    input.valid = true;
    input.steer = std::clamp(STEER_SIGN * offset * STEER_GAIN, -1.f, 1.f);
    input.throttle = 0.35f;
    input.brake = 0.f;

    static int dbg = 0;
    if ((dbg++ % 60) == 0) {
        printf("[LF] offset=%.3f steer=%.3f cx=%d imgCenter=%.1f\n",
               offset, input.steer, cx, imgCenter);
    }

    // Debug images
    if ((dbg % 30) == 0) {
        cv::Mat viz;
        cv::cvtColor(frame, viz, cv::COLOR_RGB2BGR);
        cv::rectangle(viz, cv::Rect(roiX, roiY, roiW, roiH), {0,255,0}, 2);
        int cxAbs = roiX + cx;
        cv::line(viz, {cxAbs, roiY}, {cxAbs, H-1}, {0,0,255}, 2);
        cv::line(viz, {(int)(W/2), roiY}, {(int)(W/2), H-1}, {255,0,0}, 1);
        cv::imwrite("debug_mask.png", mask);
        cv::imwrite("debug_viz.png", viz);
    }

    return input;
#endif
}

#ifdef HAVE_OPENCV
cv::Mat LineFollowerMode::captureFrame() {
    GLint vp[4];
    glGetIntegerv(GL_VIEWPORT, vp);
    int w = vp[2], h = vp[3];
    if (w <= 0 || h <= 0) { w = 1280; h = 720; }

    std::vector<unsigned char> pixels(w * h * 3);
    glPixelStorei(GL_PACK_ALIGNMENT, 1);
    glReadPixels(0, 0, w, h, GL_RGB, GL_UNSIGNED_BYTE, pixels.data());

    cv::Mat img(h, w, CV_8UC3, pixels.data());
    cv::Mat flipped;
    cv::flip(img, flipped, 0);

    // bottom 45% of screen = road
    int roiH = static_cast<int>(h * 0.45);
    int roiY = h - roiH;
    cv::Rect roi(0, roiY, w, roiH);
    cv::Mat cropped = flipped(roi).clone();

    cv::resize(cropped, cropped, cv::Size(640, 360));
    return cropped;
}
#endif
