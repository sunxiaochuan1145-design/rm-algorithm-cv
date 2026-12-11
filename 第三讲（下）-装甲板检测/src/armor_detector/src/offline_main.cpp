#include <opencv2/opencv.hpp>
#include <iostream>

#include "armor_detector/detector.hpp"

int main(int argc, char** argv)
{
    if (argc < 2) {
        std::cerr << "usage: offline_detect <image> [output.png]" << std::endl;
        return 1;
    }

    cv::Mat img = cv::imread(argv[1], cv::IMREAD_COLOR);
    if (img.empty()) {
        std::cerr << "read failed: " << argv[1] << std::endl;
        return 1;
    }

    std::vector<armor_detector::Armor> armors = armor_detector::detect(img);
    std::cout << "image " << img.cols << "x" << img.rows
              << " armors " << armors.size() << std::endl;

    cv::Mat marked = img.clone();
    for (size_t i = 0; i < armors.size(); ++i) {
        cv::Scalar color = (armors[i].color == "red")
                               ? cv::Scalar(0, 0, 255)
                               : cv::Scalar(255, 0, 0);
        for (int k = 0; k < 4; ++k) {
            cv::line(marked, armors[i].kp[k], armors[i].kp[(k + 1) % 4],
                     color, 2, cv::LINE_AA);
            cv::circle(marked, armors[i].kp[k], 3, color, -1);
            cv::putText(marked, std::to_string(k),
                        armors[i].kp[k] + cv::Point2f(4, -4),
                        cv::FONT_HERSHEY_SIMPLEX, 0.6, color, 1, cv::LINE_AA);
        }
    }

    std::string out = argc > 2 ? argv[2] : "offline_result.png";
    cv::imwrite(out, marked);
    std::cout << "saved " << out << std::endl;
    return 0;
}
