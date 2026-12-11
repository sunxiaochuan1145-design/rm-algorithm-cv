#include <rclcpp/rclcpp.hpp>
#include <sensor_msgs/msg/image.hpp>
#include <armor_interfaces/msg/armor_array.hpp>
#include <armor_interfaces/msg/armor.hpp>
#include <std_srvs/srv/trigger.hpp>

#include <opencv2/opencv.hpp>

#include <chrono>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <sstream>
#include <string>

#include "armor_detector/detector.hpp"

class ArmorDetectorNode : public rclcpp::Node
{
public:
    ArmorDetectorNode() : Node("armor_detector")
    {
        std::string home = std::getenv("HOME") ? std::getenv("HOME") : ".";
        save_dir_ = declare_parameter<std::string>("save_dir", home + "/第三讲作业/留样");

        array_pub_ = create_publisher<armor_interfaces::msg::ArmorArray>(
            "armor_array", rclcpp::QoS(1));
        image_pub_ = create_publisher<sensor_msgs::msg::Image>(
            "armor_image", rclcpp::QoS(1));

        auto qos = rclcpp::SensorDataQoS().keep_last(1);
        subscription_ = create_subscription<sensor_msgs::msg::Image>(
            "image_raw", qos,
            std::bind(&ArmorDetectorNode::on_image, this, std::placeholders::_1));

        save_srv_ = create_service<std_srvs::srv::Trigger>(
            "save_snapshot",
            std::bind(&ArmorDetectorNode::on_save, this,
                      std::placeholders::_1, std::placeholders::_2));

        RCLCPP_INFO(get_logger(), "armor detector started, waiting for bgr8 images");
        RCLCPP_INFO(get_logger(), "snapshot dir: %s (call save_snapshot)", save_dir_.c_str());
    }

private:
    void on_save(const std::shared_ptr<std_srvs::srv::Trigger::Request>,
                 std::shared_ptr<std_srvs::srv::Trigger::Response> response)
    {
        save_requested_ = true;
        response->success = true;
        response->message = "will save the next frame";
    }

    std::string stamp_name(const builtin_interfaces::msg::Time& stamp)
    {
        std::ostringstream os;
        os << stamp.sec << "_" << std::setw(9) << std::setfill('0') << stamp.nanosec;
        return os.str();
    }

    void save_snapshot(const sensor_msgs::msg::Image& msg,
                       const cv::Mat& original, const cv::Mat& marked,
                       const armor_interfaces::msg::ArmorArray& out)
    {
        std::error_code ec;
        std::filesystem::create_directories(save_dir_, ec);
        if (ec) {
            RCLCPP_ERROR(get_logger(), "create dir failed: %s", ec.message().c_str());
            save_requested_ = false;
            return;
        }

        std::string base = save_dir_ + "/" + stamp_name(msg.header.stamp);
        if (!cv::imwrite(base + "_original.png", original) ||
            !cv::imwrite(base + "_marked.png", marked)) {
            RCLCPP_ERROR(get_logger(), "write png failed: %s", base.c_str());
            save_requested_ = false;
            return;
        }

        std::ofstream yaml(base + "_armors.yaml");
        yaml << "header:\n";
        yaml << "  stamp:\n";
        yaml << "    sec: " << msg.header.stamp.sec << "\n";
        yaml << "    nanosec: " << msg.header.stamp.nanosec << "\n";
        yaml << "  frame_id: " << msg.header.frame_id << "\n";
        yaml << "image:\n";
        yaml << "  width: " << msg.width << "\n";
        yaml << "  height: " << msg.height << "\n";
        yaml << "  encoding: " << msg.encoding << "\n";
        yaml << "  step: " << msg.step << "\n";
        yaml << "armors: " << out.armors.size() << "\n";
        for (size_t i = 0; i < out.armors.size(); ++i) {
            const auto& a = out.armors[i];
            yaml << "- color: " << a.color << "\n";
            yaml << "  center: [" << a.center.x << ", " << a.center.y << "]\n";
            for (int k = 0; k < 4; ++k) {
                yaml << "  corner" << k << ": [" << a.corners[k].x
                     << ", " << a.corners[k].y << "]\n";
            }
        }
        yaml.close();

        RCLCPP_INFO(get_logger(), "snapshot saved: %s_original.png", base.c_str());
        save_requested_ = false;
    }

    void on_image(const sensor_msgs::msg::Image::SharedPtr msg)
    {
        if (msg->encoding != "bgr8") {
            RCLCPP_WARN_THROTTLE(get_logger(), *get_clock(), 2000,
                                 "expect bgr8, got '%s'", msg->encoding.c_str());
            return;
        }
        if (msg->width == 0 || msg->height == 0 || msg->data.empty() ||
            msg->step < msg->width * 3 ||
            msg->data.size() < msg->step * msg->height) {
            RCLCPP_ERROR(get_logger(), "bad image: %ux%u step=%u size=%zu",
                         msg->width, msg->height, msg->step, msg->data.size());
            return;
        }

        auto t0 = std::chrono::steady_clock::now();

        cv::Mat original(static_cast<int>(msg->height), static_cast<int>(msg->width),
                         CV_8UC3, const_cast<unsigned char*>(msg->data.data()),
                         static_cast<size_t>(msg->step));

        std::vector<armor_detector::Armor> armors = armor_detector::detect(original);

        auto t1 = std::chrono::steady_clock::now();
        double proc_ms = std::chrono::duration<double, std::milli>(t1 - t0).count();
        double delay_ms = (get_clock()->now() - rclcpp::Time(msg->header.stamp)).seconds() * 1000.0;
        proc_sum_ += proc_ms;
        delay_sum_ += delay_ms;
        ++frames_;

        armor_interfaces::msg::ArmorArray out;
        out.header = msg->header;
        for (size_t i = 0; i < armors.size(); ++i) {
            armor_interfaces::msg::Armor a;
            a.header = msg->header;
            a.color = armors[i].color;
            a.center.x = armors[i].center.x;
            a.center.y = armors[i].center.y;
            a.center.z = 0.0f;
            for (int k = 0; k < 4; ++k) {
                a.corners[k].x = armors[i].kp[k].x;
                a.corners[k].y = armors[i].kp[k].y;
                a.corners[k].z = 0.0f;
            }
            out.armors.push_back(a);
        }
        array_pub_->publish(out);

        cv::Mat marked = original.clone();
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
                            cv::FONT_HERSHEY_SIMPLEX, 0.5, color, 1, cv::LINE_AA);
            }
        }

        sensor_msgs::msg::Image img_msg;
        img_msg.header = msg->header;
        img_msg.height = marked.rows;
        img_msg.width = marked.cols;
        img_msg.encoding = "bgr8";
        img_msg.step = static_cast<uint32_t>(marked.cols * 3);
        img_msg.data.assign(marked.data, marked.data + img_msg.step * marked.rows);
        image_pub_->publish(img_msg);

        if (save_requested_) {
            save_snapshot(*msg, original, marked, out);
        }

        if (frames_ % 60 == 0) {
            RCLCPP_INFO(get_logger(), "frames=%ld proc_avg=%.2fms delay_avg=%.2fms",
                        frames_, proc_sum_ / frames_, delay_sum_ / frames_);
        }
    }

    std::string save_dir_;
    bool save_requested_ = false;
    long frames_ = 0;
    double proc_sum_ = 0.0;
    double delay_sum_ = 0.0;

    rclcpp::Publisher<armor_interfaces::msg::ArmorArray>::SharedPtr array_pub_;
    rclcpp::Publisher<sensor_msgs::msg::Image>::SharedPtr image_pub_;
    rclcpp::Subscription<sensor_msgs::msg::Image>::SharedPtr subscription_;
    rclcpp::Service<std_srvs::srv::Trigger>::SharedPtr save_srv_;
};

int main(int argc, char** argv)
{
    rclcpp::init(argc, argv);
    rclcpp::spin(std::make_shared<ArmorDetectorNode>());
    rclcpp::shutdown();
    return 0;
}
