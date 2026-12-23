#!/usr/bin/env python3
"""Keyboard teleop for the STM32 Ackermann car.

Topics (must match Core/Src/microros_app.c):
  /microROS_cmd    std_msgs/Int32  0=stop, 1..max_pwm=base PWM (forward only)
  /microROS_steer  std_msgs/Int32  steering angle in degrees, left positive, +/-15 max
"""

import select
import sys
import termios
import tty

import rclpy
from rclpy.node import Node
from std_msgs.msg import Int32

HELP = """
阿克曼小车键盘控制
  w / s : 增加 / 减少基础 PWM（前进，不能倒车；这是当前 STM32 固件的限制）
  a / d : 向左 / 向右打方向（2° 一步，最大 ±15°）
  c     : 舵机回中
  空格 或 x : 立即停车并把舵机回中
  q     : 停车回中并退出
注意：第一次上车测试务必把轮子悬空，先低速！
"""


def clamp(value, low, high):
    return max(low, min(high, value))


class AckermannTeleop(Node):
    def __init__(self):
        super().__init__("ackermann_teleop")
        self.declare_parameter("max_pwm", 200)
        self.declare_parameter("speed_step", 20)
        self.declare_parameter("max_steer_deg", 15)
        self.declare_parameter("steer_step_deg", 2)

        self.max_pwm = int(self.get_parameter("max_pwm").value)
        self.speed_step = int(self.get_parameter("speed_step").value)
        self.max_steer = int(self.get_parameter("max_steer_deg").value)
        self.steer_step = int(self.get_parameter("steer_step_deg").value)
        self.max_pwm = clamp(self.max_pwm, 1, 400)
        self.speed_step = max(1, self.speed_step)
        self.max_steer = clamp(self.max_steer, 1, 15)
        self.steer_step = max(1, self.steer_step)

        self.speed = 0
        self.steer = 0
        self.cmd_pub = self.create_publisher(Int32, "/microROS_cmd", 10)
        self.steer_pub = self.create_publisher(Int32, "/microROS_steer", 10)

    def publish_cmd(self):
        msg = Int32()
        msg.data = int(self.speed)
        self.cmd_pub.publish(msg)

    def publish_steer(self):
        msg = Int32()
        msg.data = int(self.steer)
        self.steer_pub.publish(msg)

    def stop(self):
        self.speed = 0
        self.steer = 0
        self.publish_cmd()
        self.publish_steer()

    def show_state(self):
        print(
            f"PWM={self.speed}/{self.max_pwm}  转向={self.steer:+d}° "
            f"(左正，限幅 ±{self.max_steer}°)",
            flush=True,
        )

    def handle_key(self, key):
        if key in ("w", "W"):
            self.speed = clamp(self.speed + self.speed_step, 0, self.max_pwm)
            self.publish_cmd()
        elif key in ("s", "S"):
            self.speed = clamp(self.speed - self.speed_step, 0, self.max_pwm)
            self.publish_cmd()
        elif key in ("a", "A"):
            self.steer = clamp(self.steer + self.steer_step, -self.max_steer, self.max_steer)
            self.publish_steer()
        elif key in ("d", "D"):
            self.steer = clamp(self.steer - self.steer_step, -self.max_steer, self.max_steer)
            self.publish_steer()
        elif key in ("c", "C"):
            self.steer = 0
            self.publish_steer()
        elif key in (" ", "x", "X"):
            self.stop()
        elif key in ("q", "Q"):
            self.stop()
            return False
        else:
            return True
        self.show_state()
        return True


def main(args=None):
    rclpy.init(args=args)
    node = AckermannTeleop()
    if not sys.stdin.isatty():
        node.get_logger().error("teleop_ackermann 需要交互式终端（请在 SSH 中加 -t 或在板上直接运行）")
        node.destroy_node()
        rclpy.shutdown()
        return

    fd = sys.stdin.fileno()
    old_settings = termios.tcgetattr(fd)
    print(HELP, flush=True)
    node.stop()
    node.show_state()
    running = True
    try:
        tty.setcbreak(fd)
        while running and rclpy.ok():
            rclpy.spin_once(node, timeout_sec=0.0)
            ready, _, _ = select.select([sys.stdin], [], [], 0.1)
            if ready:
                key = sys.stdin.read(1)
                running = node.handle_key(key)
    except KeyboardInterrupt:
        pass
    finally:
        termios.tcsetattr(fd, termios.TCSADRAIN, old_settings)
        node.stop()
        node.destroy_node()
        rclpy.shutdown()


if __name__ == "__main__":
    main()
