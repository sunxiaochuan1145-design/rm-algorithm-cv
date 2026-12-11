cmake_minimum_required(VERSION 3.16)
project(armor_detector)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(ament_cmake REQUIRED)
find_package(rclcpp REQUIRED)
find_package(sensor_msgs REQUIRED)
find_package(geometry_msgs REQUIRED)
find_package(std_msgs REQUIRED)
find_package(std_srvs REQUIRED)
find_package(OpenCV REQUIRED)
find_package(armor_interfaces REQUIRED)

add_library(armor_core src/detector.cpp)
target_include_directories(armor_core PUBLIC
  $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
  $<INSTALL_INTERFACE:include>)
target_link_libraries(armor_core ${OpenCV_LIBS})

add_executable(detector_node src/detector_node.cpp)
target_link_libraries(detector_node armor_core ${OpenCV_LIBS})
ament_target_dependencies(detector_node
  rclcpp sensor_msgs geometry_msgs std_msgs std_srvs armor_interfaces OpenCV)

add_executable(offline_detect src/offline_main.cpp)
target_link_libraries(offline_detect armor_core ${OpenCV_LIBS})

install(TARGETS detector_node offline_detect DESTINATION lib/${PROJECT_NAME})
install(DIRECTORY include/ DESTINATION include)
install(DIRECTORY test DESTINATION share/${PROJECT_NAME})

ament_package()
