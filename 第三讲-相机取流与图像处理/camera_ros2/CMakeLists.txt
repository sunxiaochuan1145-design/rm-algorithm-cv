cmake_minimum_required(VERSION 3.8)
project(camera_ros2)

if(NOT CMAKE_CXX_STANDARD)
  set(CMAKE_CXX_STANDARD 17)
  set(CMAKE_CXX_STANDARD_REQUIRED ON)
endif()

find_package(ament_cmake REQUIRED)
find_package(rclcpp REQUIRED)
find_package(sensor_msgs REQUIRED)

set(MVS_ROOT "/opt/MVS" CACHE PATH "Hikvision MVS SDK root")
set(MVSDK_ROOT "/opt/MVSDK" CACHE PATH "MindVision MVSDK root")

set(MVS_LIB "")
if(EXISTS "${MVS_ROOT}/lib/64/libMvCameraControl.so")
  set(MVS_LIB "${MVS_ROOT}/lib/64/libMvCameraControl.so")
elseif(EXISTS "${MVS_ROOT}/lib/aarch64/libMvCameraControl.so")
  set(MVS_LIB "${MVS_ROOT}/lib/aarch64/libMvCameraControl.so")
endif()

if(EXISTS "${MVS_ROOT}/include/MvCameraControl.h" AND MVS_LIB)
  add_executable(hik_camera_node src/hik_node.cpp)
  target_include_directories(hik_camera_node PRIVATE "${MVS_ROOT}/include")
  target_link_libraries(hik_camera_node "${MVS_LIB}")
  ament_target_dependencies(hik_camera_node rclcpp sensor_msgs)
  install(TARGETS hik_camera_node DESTINATION lib/${PROJECT_NAME})
endif()

set(MVSDK_LIB "")
if(EXISTS "${MVSDK_ROOT}/lib/libMVSDK.so")
  set(MVSDK_LIB "${MVSDK_ROOT}/lib/libMVSDK.so")
elseif(EXISTS "${MVSDK_ROOT}/lib/aarch64/libMVSDK.so")
  set(MVSDK_LIB "${MVSDK_ROOT}/lib/aarch64/libMVSDK.so")
endif()

if(EXISTS "${MVSDK_ROOT}/include/CameraApi.h" AND MVSDK_LIB)
  add_executable(mv_camera_node src/mv_node.cpp)
  target_include_directories(mv_camera_node PRIVATE "${MVSDK_ROOT}/include")
  target_link_libraries(mv_camera_node "${MVSDK_LIB}")
  ament_target_dependencies(mv_camera_node rclcpp sensor_msgs)
  install(TARGETS mv_camera_node DESTINATION lib/${PROJECT_NAME})
endif()

if(NOT TARGET hik_camera_node AND NOT TARGET mv_camera_node)
  message(FATAL_ERROR "no camera sdk found, set MVS_ROOT or MVSDK_ROOT")
endif()

install(PROGRAMS scripts/save_frame.py DESTINATION lib/${PROJECT_NAME} RENAME save_frame)
install(FILES README.md DESTINATION share/${PROJECT_NAME})

ament_package()
