#!/usr/bin/env python3
import rclpy
from rclpy.node import Node
from sensor_msgs.msg import Image


class SaveFrame(Node):
    def __init__(self):
        super().__init__("save_frame")
        self.subscription = self.create_subscription(Image, "image_raw", self.callback, 10)
        self.saved = False

    def callback(self, msg):
        if self.saved:
            return
        self.saved = True
        with open("frame.pgm", "wb") as f:
            f.write(("P5\n%d %d\n255\n" % (msg.width, msg.height)).encode())
            f.write(bytes(msg.data))
        print("topic: image_raw")
        print("stamp:", msg.header.stamp.sec, msg.header.stamp.nanosec)
        print("frame_id:", msg.header.frame_id)
        print("width:", msg.width)
        print("height:", msg.height)
        print("encoding:", msg.encoding)
        print("step:", msg.step)
        print("saved: frame.pgm")


def main():
    rclpy.init()
    node = SaveFrame()
    while rclpy.ok() and not node.saved:
        rclpy.spin_once(node)
    node.destroy_node()
    rclpy.shutdown()


if __name__ == "__main__":
    main()
