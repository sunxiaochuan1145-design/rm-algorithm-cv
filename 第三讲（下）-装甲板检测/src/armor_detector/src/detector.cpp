#include "armor_detector/detector.hpp"

#include <algorithm>
#include <cmath>

namespace armor_detector
{

namespace
{

float dir_angle(const Bar& b)
{
    float a = std::atan2(b.tip2.y - b.tip1.y, b.tip2.x - b.tip1.x);
    if (a < 0) a += static_cast<float>(CV_PI);
    return a;
}

std::vector<Bar> find_bars(const cv::Mat& mask, bool blue)
{
    cv::Mat closed;
    cv::morphologyEx(mask, closed, cv::MORPH_CLOSE,
                     cv::getStructuringElement(cv::MORPH_RECT, cv::Size(3, 3)));

    std::vector<std::vector<cv::Point>> contours;
    cv::findContours(closed, contours, cv::RETR_EXTERNAL, cv::CHAIN_APPROX_SIMPLE);

    std::vector<Bar> bars;
    for (size_t i = 0; i < contours.size(); ++i) {
        if (cv::contourArea(contours[i]) < 30) continue;

        cv::RotatedRect rect = cv::minAreaRect(contours[i]);
        cv::Point2f p[4];
        rect.points(p);

        float sides[4];
        for (int k = 0; k < 4; ++k) sides[k] = cv::norm(p[k] - p[(k + 1) % 4]);
        float mn = *std::min_element(sides, sides + 4);
        float mx = *std::max_element(sides, sides + 4);

        if (mn < 2.5f || mx < 8.0f || mx / mn < 1.4f) continue;

        Bar b;
        b.center = rect.center;
        for (int k = 0; k < 4; ++k) b.pts[k] = p[k];
        b.tip1 = p[0];
        b.tip2 = p[1];
        for (int k = 0; k < 4; ++k) {
            if (std::abs(cv::norm(p[k] - p[(k + 1) % 4]) - mx) < 1e-3f) {
                b.tip1 = p[k];
                b.tip2 = p[(k + 1) % 4];
                break;
            }
        }
        b.length = mx;
        b.width = mn;
        b.angle = rect.angle;
        bars.push_back(b);
    }
    return bars;
}

std::vector<std::pair<int, int>> pair_bars(const std::vector<Bar>& bars)
{
    std::vector<std::pair<int, int>> pairs;
    for (size_t i = 0; i < bars.size(); ++i) {
        for (size_t j = i + 1; j < bars.size(); ++j) {
            const Bar& a = bars[i];
            const Bar& b = bars[j];

            float len_max = std::max(a.length, b.length);
            float len_min = std::min(a.length, b.length);
            if (len_max <= 0 || (len_max - len_min) / len_max > 0.3f) continue;

            float da = std::abs(dir_angle(a) - dir_angle(b));
            if (da > static_cast<float>(CV_PI) / 2) da = static_cast<float>(CV_PI) - da;
            if (da > 8.0f * static_cast<float>(CV_PI) / 180.0f) continue;

            cv::Point2f dir(std::cos(dir_angle(a)), std::sin(dir_angle(a)));
            cv::Point2f d = b.center - a.center;

            float along = std::abs(d.x * dir.x + d.y * dir.y);
            float perp = std::abs(d.x * dir.y - d.y * dir.x);
            if (along > 0.5f * len_min) continue;

            float avg_len = (a.length + b.length) * 0.5f;
            if (perp < 1.2f * avg_len || perp > 4.5f * avg_len) continue;

            pairs.push_back(std::make_pair(static_cast<int>(i), static_cast<int>(j)));
        }
    }
    return pairs;
}

float armor_cost(const std::vector<Bar>& bars, int i, int j)
{
    const Bar& a = bars[i];
    const Bar& b = bars[j];
    float len_max = std::max(a.length, b.length);
    float len_min = std::min(a.length, b.length);
    float len_diff = (len_max - len_min) / len_max;

    cv::Point2f d = b.center - a.center;
    float perp = std::abs(d.x * std::sin(dir_angle(a)) - d.y * std::cos(dir_angle(a)));
    float avg_len = (a.length + b.length) * 0.5f;
    return len_diff + std::abs(perp / avg_len - 2.2f);
}

Armor make_armor(const std::vector<Bar>& bars, int i, int j, const cv::Mat& img)
{
    const Bar& a = bars[i];
    const Bar& b = bars[j];
    const Bar* left = &a;
    const Bar* right = &b;
    if (a.center.x > b.center.x) {
        left = &b;
        right = &a;
    }

    cv::Point2f lu = (left->tip1.y < left->tip2.y) ? left->tip1 : left->tip2;
    cv::Point2f ll = (left->tip1.y < left->tip2.y) ? left->tip2 : left->tip1;
    cv::Point2f ru = (right->tip1.y < right->tip2.y) ? right->tip1 : right->tip2;
    cv::Point2f rl = (right->tip1.y < right->tip2.y) ? right->tip2 : right->tip1;

    Armor ar;
    ar.kp[0] = lu;
    ar.kp[1] = ru;
    ar.kp[2] = rl;
    ar.kp[3] = ll;
    ar.center = (lu + ru + rl + ll) * 0.25f;

    cv::Mat mask = cv::Mat::zeros(img.size(), CV_8U);
    std::vector<cv::Point> poly;
    for (int k = 0; k < 4; ++k) {
        poly.push_back(cv::Point(cvRound(left->pts[k].x), cvRound(left->pts[k].y)));
    }
    cv::fillConvexPoly(mask, poly, 255);
    for (int k = 0; k < 4; ++k) {
        poly[k] = cv::Point(cvRound(right->pts[k].x), cvRound(right->pts[k].y));
    }
    cv::fillConvexPoly(mask, poly, 255);

    cv::Scalar mean_bgr = cv::mean(img, mask);
    ar.color = (mean_bgr[2] - mean_bgr[0] > 0) ? "red" : "blue";
    return ar;
}

float quad_bbox_iou(const Armor& x, const Armor& y)
{
    float x0 = 1e9f, y0 = 1e9f, x1 = -1e9f, y1 = -1e9f;
    float a0 = 1e9f, b0 = 1e9f, a1 = -1e9f, b1 = -1e9f;
    for (int k = 0; k < 4; ++k) {
        x0 = std::min(x0, x.kp[k].x); y0 = std::min(y0, x.kp[k].y);
        x1 = std::max(x1, x.kp[k].x); y1 = std::max(y1, x.kp[k].y);
        a0 = std::min(a0, y.kp[k].x); b0 = std::min(b0, y.kp[k].y);
        a1 = std::max(a1, y.kp[k].x); b1 = std::max(b1, y.kp[k].y);
    }
    float ix0 = std::max(x0, a0), iy0 = std::max(y0, b0);
    float ix1 = std::min(x1, a1), iy1 = std::min(y1, b1);
    float inter = std::max(0.0f, ix1 - ix0) * std::max(0.0f, iy1 - iy0);
    float uni = (x1 - x0) * (y1 - y0) + (a1 - a0) * (b1 - b0) - inter;
    return uni <= 0 ? 0 : inter / uni;
}

std::vector<Armor> select_armors(const std::vector<Bar>& bars,
                                 const std::vector<std::pair<int, int>>& pairs,
                                 const cv::Mat& img)
{
    std::vector<int> order(pairs.size());
    for (size_t i = 0; i < order.size(); ++i) order[i] = static_cast<int>(i);
    std::sort(order.begin(), order.end(), [&](int p, int q) {
        return armor_cost(bars, pairs[p].first, pairs[p].second) <
               armor_cost(bars, pairs[q].first, pairs[q].second);
    });

    std::vector<char> used(bars.size(), 0);
    std::vector<Armor> kept;
    for (size_t n = 0; n < order.size(); ++n) {
        int idx = order[n];
        int i = pairs[idx].first;
        int j = pairs[idx].second;
        if (used[i] || used[j]) continue;

        Armor ar = make_armor(bars, i, j, img);
        bool overlap = false;
        for (size_t k = 0; k < kept.size(); ++k) {
            if (quad_bbox_iou(ar, kept[k]) > 0.3f) { overlap = true; break; }
        }
        if (overlap) continue;

        used[i] = used[j] = 1;
        kept.push_back(ar);
    }
    return kept;
}

}  // namespace

std::vector<Armor> detect(const cv::Mat& bgr)
{
    std::vector<Armor> armors;
    if (bgr.empty() || bgr.type() != CV_8UC3) return armors;

    std::vector<cv::Mat> channels;
    cv::split(bgr, channels);
    cv::Mat B = channels[0];
    cv::Mat G = channels[1];
    cv::Mat R = channels[2];

    cv::Mat R16, B16, G16;
    R.convertTo(R16, CV_16S);
    B.convertTo(B16, CV_16S);
    G.convertTo(G16, CV_16S);

    cv::Mat red_mask, blue_mask;
    cv::threshold(R16 - B16, red_mask, 50, 255, cv::THRESH_BINARY);
    red_mask.convertTo(red_mask, CV_8U);

    cv::Mat red_bright;
    cv::threshold(R, red_bright, 70, 255, cv::THRESH_BINARY);
    cv::bitwise_and(red_mask, red_bright, red_mask);

    cv::Mat blue_vs_red, blue_vs_green, blue_bright;
    cv::threshold(B16 - R16, blue_vs_red, 80, 255, cv::THRESH_BINARY);
    cv::threshold(B16 - G16, blue_vs_green, 80, 255, cv::THRESH_BINARY);
    cv::threshold(B, blue_bright, 100, 255, cv::THRESH_BINARY);
    cv::bitwise_and(blue_vs_red, blue_vs_green, blue_mask);
    blue_mask.convertTo(blue_mask, CV_8U);
    blue_bright.convertTo(blue_bright, CV_8U);
    cv::bitwise_and(blue_mask, blue_bright, blue_mask);

    cv::Mat blue_kernel = cv::getStructuringElement(cv::MORPH_RECT, cv::Size(1, 5));
    cv::morphologyEx(blue_mask, blue_mask, cv::MORPH_OPEN, blue_kernel);

    std::vector<Bar> red_bars = find_bars(red_mask, false);
    std::vector<Bar> blue_bars = find_bars(blue_mask, true);

    std::vector<Armor> red = select_armors(red_bars, pair_bars(red_bars), bgr);
    std::vector<Armor> blue = select_armors(blue_bars, pair_bars(blue_bars), bgr);
    armors.insert(armors.end(), red.begin(), red.end());
    armors.insert(armors.end(), blue.begin(), blue.end());
    return armors;
}

}  // namespace armor_detector
