#!/usr/bin/env python3
"""把一张图片按 bgr8 反复发布到 image_raw，模拟工业相机，用于无相机调试。"""
import sys
import time

import numpy as np
import rclpy
from PIL import Image as PILImage
from rclpy.node import Node
from sensor_msgs.msg import Image

if len(sys.argv) < 2:
    print("用法: python3 pub_image.py <图片路径>")
    sys.exit(1)
PATH = sys.argv[1]

rclpy.init()
node = Node("mock_camera")
pub = node.create_publisher(Image, "image_raw", 1)

rgb = np.array(PILImage.open(PATH).convert("RGB"))
bgr = rgb[:, :, ::-1].copy()
h, w = bgr.shape[:2]

msg = Image()
msg.height = int(h)
msg.width = int(w)
msg.encoding = "bgr8"
msg.step = int(w * 3)
msg.data = bgr.tobytes()
msg.header.frame_id = "camera"

for _ in range(120):
    msg.header.stamp = node.get_clock().now().to_msg()
    pub.publish(msg)
    time.sleep(0.05)

node.destroy_node()
rclpy.shutdown()
