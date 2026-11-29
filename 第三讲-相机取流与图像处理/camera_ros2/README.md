目录结构

```
camera_ros2
├── CMakeLists.txt
├── package.xml
├── README.md
├── scripts
│   └── save_frame.py
└── src
    ├── hik_node.cpp
    └── mv_node.cpp
```

编译

`camera_ros2` 在`src` 下：

```bash
mkdir -p ~/camera_ws/src
cp -r camera_ros2 ~/camera_ws/src/
cd ~/camera_ws
source /opt/ros/humble/setup.bash
colcon build --packages-select camera_ros2
source install/setup.bash
```

运行

海康相机：

```bash
ros2 run camera_ros2 hik_camera_node
```

迈德威视相机：

```bash
ros2 run camera_ros2 mv_camera_node
```

指定 `frame_id`：

```bash
ros2 run camera_ros2 hik_camera_node --ros-args -p frame_id:=hik_camera
```

## 话题与消息

| 项目                | 内容                        |
| ----------------- | ------------------------- |
| 话题                | `image_raw`               |
| 消息类型              | `sensor_msgs/msg/Image`   |


## 验收

运行节点后，另开一个终端执行：

```bash
ros2 run camera_ros2 save_frame > frame_info.txt
```

脚本订阅到第一帧后保存 `frame.pgm`，并把该帧的 `stamp`、`frame_id`、`width`、`height`、`encoding`、`step` 打印到 `frame_info.txt`。`frame.pgm` 是 8 位灰度图，可直接用图片查看器打开，也可转成 PNG 后提交。

`frame.pgm` 与 `frame_info.txt` 来自同一条消息，满足「同帧留样」要求。

  常见问题
编译通过但运行时报找不到 `libMvCameraControl.so`：把 SDK 库目录加入环境变量：

```bash
export LD_LIBRARY_PATH=/opt/MVS/lib/64:$LD_LIBRARY_PATH
```

Jetson 等 ARM 平台的库目录通常是 `/opt/MVS/lib/aarch64`，CMake 已按该路径做回退查找；迈德威视同理。

提交清单

- 源码：`src/hik_node.cpp`、`src/mv_node.cpp`
- 构建文件：`CMakeLists.txt`、`package.xml`
- 说明文档：本 README
- 留样：`frame.pgm`、`frame_info.txt`
