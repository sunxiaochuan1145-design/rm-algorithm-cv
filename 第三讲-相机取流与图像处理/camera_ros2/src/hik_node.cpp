#include <cstring>
#include <memory>
#include <string>

#include "MvCameraControl.h"
#include "rclcpp/rclcpp.hpp"
#include "sensor_msgs/msg/image.hpp"

int main(int argc, char ** argv)
{
  rclcpp::init(argc, argv);
  auto node = std::make_shared<rclcpp::Node>("hik_camera_node");
  auto image_pub = node->create_publisher<sensor_msgs::msg::Image>("image_raw", 10);
  std::string frame_id = node->declare_parameter<std::string>("frame_id", "camera");

  int ret = MV_CC_Initialize();
  if (ret != MV_OK) {
    RCLCPP_ERROR(node->get_logger(), "MV_CC_Initialize failed: 0x%x", (unsigned int)ret);
    rclcpp::shutdown();
    return 1;
  }

  MV_CC_DEVICE_INFO_LIST device_list;
  memset(&device_list, 0, sizeof(device_list));
  ret = MV_CC_EnumDevices(MV_GIGE_DEVICE | MV_USB_DEVICE, &device_list);
  if (ret != MV_OK) {
    RCLCPP_ERROR(node->get_logger(), "MV_CC_EnumDevices failed: 0x%x", (unsigned int)ret);
    MV_CC_Finalize();
    rclcpp::shutdown();
    return 1;
  }
  if (device_list.nDeviceNum == 0) {
    RCLCPP_ERROR(node->get_logger(), "no hikvision camera found");
    MV_CC_Finalize();
    rclcpp::shutdown();
    return 1;
  }

  void * handle = nullptr;
  ret = MV_CC_CreateHandle(&handle, device_list.pDeviceInfo[0]);
  if (ret != MV_OK) {
    RCLCPP_ERROR(node->get_logger(), "MV_CC_CreateHandle failed: 0x%x", (unsigned int)ret);
    MV_CC_Finalize();
    rclcpp::shutdown();
    return 1;
  }

  ret = MV_CC_OpenDevice(handle);
  if (ret != MV_OK) {
    RCLCPP_ERROR(node->get_logger(), "MV_CC_OpenDevice failed: 0x%x", (unsigned int)ret);
    MV_CC_DestroyHandle(handle);
    MV_CC_Finalize();
    rclcpp::shutdown();
    return 1;
  }

  ret = MV_CC_SetEnumValue(handle, "TriggerMode", 0);
  if (ret != MV_OK) {
    RCLCPP_ERROR(node->get_logger(), "set TriggerMode failed: 0x%x", (unsigned int)ret);
    MV_CC_CloseDevice(handle);
    MV_CC_DestroyHandle(handle);
    MV_CC_Finalize();
    rclcpp::shutdown();
    return 1;
  }

  ret = MV_CC_SetEnumValue(handle, "PixelFormat", PixelType_Gvsp_Mono8);
  if (ret != MV_OK) {
    RCLCPP_ERROR(node->get_logger(), "set PixelFormat failed: 0x%x", (unsigned int)ret);
    MV_CC_CloseDevice(handle);
    MV_CC_DestroyHandle(handle);
    MV_CC_Finalize();
    rclcpp::shutdown();
    return 1;
  }

  ret = MV_CC_StartGrabbing(handle);
  if (ret != MV_OK) {
    RCLCPP_ERROR(node->get_logger(), "MV_CC_StartGrabbing failed: 0x%x", (unsigned int)ret);
    MV_CC_CloseDevice(handle);
    MV_CC_DestroyHandle(handle);
    MV_CC_Finalize();
    rclcpp::shutdown();
    return 1;
  }

  RCLCPP_INFO(node->get_logger(), "hikvision camera started, publishing mono8 on image_raw");

  while (rclcpp::ok()) {
    MV_FRAME_OUT frame;
    memset(&frame, 0, sizeof(frame));
    ret = MV_CC_GetImageBuffer(handle, &frame, 1000);
    if (ret != MV_OK) {
      RCLCPP_WARN(node->get_logger(), "get image failed: 0x%x", (unsigned int)ret);
      continue;
    }

    sensor_msgs::msg::Image msg;
    msg.header.stamp = node->now();
    msg.header.frame_id = frame_id;
    msg.height = frame.stFrameInfo.nHeight;
    msg.width = frame.stFrameInfo.nWidth;
    msg.encoding = "mono8";
    msg.is_bigendian = 0;
    msg.step = msg.width;
    msg.data.resize(msg.step * msg.height);
    memcpy(msg.data.data(), frame.pBufAddr, msg.data.size());

    image_pub->publish(msg);
    MV_CC_FreeImageBuffer(handle, &frame);
  }

  MV_CC_StopGrabbing(handle);
  MV_CC_CloseDevice(handle);
  MV_CC_DestroyHandle(handle);
  MV_CC_Finalize();
  if (rclcpp::ok()) {
    rclcpp::shutdown();
  }
  return 0;
}
