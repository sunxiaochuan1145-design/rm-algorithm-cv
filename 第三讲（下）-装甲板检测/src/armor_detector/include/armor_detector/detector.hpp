#pragma once

#include <opencv2/opencv.hpp>
#include <string>
#include <vector>

namespace armor_detector
{

struct Bar
{
    cv::Point2f center;
    cv::Point2f pts[4];
    cv::Point2f tip1;
    cv::Point2f tip2;
    float length = 0.0f;
    float width = 0.0f;
    float angle = 0.0f;
};

struct Armor
{
    cv::Point2f kp[4];
    cv::Point2f center;
    std::string color;
};

std::vector<Armor> detect(const cv::Mat& bgr);

}  // namespace armor_detector
