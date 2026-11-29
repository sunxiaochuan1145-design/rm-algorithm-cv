#include <cstring>
#include <memory>
#include <string>
#include <vector>

#include "CameraApi.h"
#include "CameraDefine.h"
#include "CameraStatus.h"
#include "rclcpp/rclcpp.hpp"
#include "sensor_msgs/msg/image.hpp"

int main(int argc, char ** argv)
{
  rclcpp::init(argc, argv);
  auto node = std::make_shared<rclcpp::Node>("mv_camera_node");
  auto image_pub = node->create_publisher<sensor_msgs::msg::Image>("image_raw", 10);
  std::string frame_id = node->declare_parameter<std::string>("frame_id", "camera");

  int status = CameraSdkInit(1);
  if (status != CAMERA_STATUS_SUCCESS) {
    RCLCPP_ERROR(node->get_logger(), "CameraSdkInit failed: %d", status);
    rclcpp::shutdown();
    return 1;
  }

  tSdkCameraDevInfo device_list[8];
  int device_count = 8;
  status = CameraEnumerateDevice(device_list, &device_count);
  if (status != CAMERA_STATUS_SUCCESS) {
    RCLCPP_ERROR(node->get_logger(), "CameraEnumerateDevice failed: %d", status);
    rclcpp::shutdown();
    return 1;
  }
  if (device_count == 0) {
    RCLCPP_ERROR(node->get_logger(), "no mindvision camera found");
    rclcpp::shutdown();
    return 1;
  }

  CameraHandle handle = -1;
  status = CameraInit(&device_list[0], -1, -1, &handle);
  if (status != CAMERA_STATUS_SUCCESS) {
    RCLCPP_ERROR(node->get_logger(), "CameraInit failed: %d", status);
    rclcpp::shutdown();
    return 1;
  }

  status = CameraSetTriggerMode(handle, 0);
  if (status != CAMERA_STATUS_SUCCESS) {
    RCLCPP_ERROR(node->get_logger(), "CameraSetTriggerMode failed: %d", status);
    CameraUnInit(handle);
    rclcpp::shutdown();
    return 1;
  }

  status = CameraSetIspOutFormat(handle, CAMERA_MEDIA_TYPE_MONO8);
  if (status != CAMERA_STATUS_SUCCESS) {
    RCLCPP_ERROR(node->get_logger(), "CameraSetIspOutFormat failed: %d", status);
    CameraUnInit(handle);
    rclcpp::shutdown();
    return 1;
  }

  status = CameraPlay(handle);
  if (status != CAMERA_STATUS_SUCCESS) {
    RCLCPP_ERROR(node->get_logger(), "CameraPlay failed: %d", status);
    CameraUnInit(handle);
    rclcpp::shutdown();
    return 1;
  }

  RCLCPP_INFO(node->get_logger(), "mindvision camera started, publishing mono8 on image_raw");

  while (rclcpp::ok()) {
    tSdkFrameHead frame_info;
    unsigned char * raw = nullptr;
    status = CameraGetImageBuffer(handle, &frame_info, &raw, 1000);
    if (status != CAMERA_STATUS_SUCCESS) {
      RCLCPP_WARN(node->get_logger(), "get image failed: %d", status);
      continue;
    }

    int width = frame_info.iWidth;
    int height = frame_info.iHeight;
    std::vector<unsigned char> gray(width * height);
    status = CameraImageProcess(handle, raw, gray.data(), &frame_info);
    if (status == CAMERA_STATUS_SUCCESS) {
      sensor_msgs::msg::Image msg;
      msg.header.stamp = node->now();
      msg.header.frame_id = frame_id;
      msg.height = height;
      msg.width = width;
      msg.encoding = "mono8";
      msg.is_bigendian = 0;
      msg.step = width;
      msg.data.assign(gray.begin(), gray.end());
      image_pub->publish(msg);
    }

    CameraReleaseImageBuffer(handle, raw);
  }

  CameraUnInit(handle);
  if (rclcpp::ok()) {
    rclcpp::shutdown();
  }
  return 0;
}
