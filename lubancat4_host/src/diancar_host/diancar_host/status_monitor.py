#!/usr/bin/env python3
"""Print the STM32 micro-ROS telemetry at 2 Hz."""

import rclpy
from rclpy.node import Node
from std_msgs.msg import Int32


class StatusMonitor(Node):
    def __init__(self):
        super().__init__("stm32_status_monitor")
        self.yaw_raw = None
        self.left = None
        self.right = None
        self.create_subscription(Int32, "/microROS_int32", self._yaw_cb, 10)
        self.create_subscription(Int32, "/microROS_encoder_left", self._left_cb, 10)
        self.create_subscription(Int32, "/microROS_encoder_right", self._right_cb, 10)
        self.create_timer(0.5, self._show)

    def _yaw_cb(self, msg):
        self.yaw_raw = msg.data

    def _left_cb(self, msg):
        self.left = msg.data

    def _right_cb(self, msg):
        self.right = msg.data

    def _fmt(self, value, fmt):
        return "---" if value is None else fmt.format(value)

    def _show(self):
        yaw = "---" if self.yaw_raw is None else f"{self.yaw_raw / 100.0:.2f} deg"
        print(
            f"yaw={yaw}  encoder_left={self._fmt(self.left, '{}')}  "
            f"encoder_right={self._fmt(self.right, '{}')}",
            flush=True,
        )


def main(args=None):
    rclpy.init(args=args)
    node = StatusMonitor()
    try:
        rclpy.spin(node)
    except KeyboardInterrupt:
        pass
    finally:
        node.destroy_node()
        rclpy.shutdown()


if __name__ == "__main__":
    main()
