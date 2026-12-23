#!/usr/bin/env python3
"""Publish the static TF base_link -> camera_link for the Astra Pro mount.

Run as ROS node `camera_tf` (launched by slam.launch.py). The upstream
astra_camera driver publishes camera_link -> camera_*_frame ->
camera_*_optical_frame itself, so only the vehicle base to camera_link
transform has to be provided here.
"""

import math

import rclpy
from geometry_msgs.msg import TransformStamped
from rclpy.node import Node
from tf2_ros import StaticTransformBroadcaster


def quaternion_from_rpy(roll, pitch, yaw):
    """Roll/pitch/yaw (rad, ZYX) to quaternion (x, y, z, w)."""
    cr, sr = math.cos(roll * 0.5), math.sin(roll * 0.5)
    cp, sp = math.cos(pitch * 0.5), math.sin(pitch * 0.5)
    cy, sy = math.cos(yaw * 0.5), math.sin(yaw * 0.5)
    return (
        sr * cp * cy - cr * sp * sy,
        cr * sp * cy + sr * cp * sy,
        cr * cp * sy - sr * sp * cy,
        cr * cp * cy + sr * sp * sy,
    )


class CameraStaticTf(Node):
    def __init__(self):
        super().__init__("camera_static_tf")
        for name in ("x", "y", "z", "roll", "pitch", "yaw"):
            self.declare_parameter(name, 0.0)
        self.declare_parameter("frame_id", "base_link")
        self.declare_parameter("child_frame_id", "camera_link")

        parent = str(self.get_parameter("frame_id").value)
        child = str(self.get_parameter("child_frame_id").value)
        x = float(self.get_parameter("x").value)
        y = float(self.get_parameter("y").value)
        z = float(self.get_parameter("z").value)
        roll = float(self.get_parameter("roll").value)
        pitch = float(self.get_parameter("pitch").value)
        yaw = float(self.get_parameter("yaw").value)

        msg = TransformStamped()
        msg.header.stamp = self.get_clock().now().to_msg()
        msg.header.frame_id = parent
        msg.child_frame_id = child
        msg.transform.translation.x = x
        msg.transform.translation.y = y
        msg.transform.translation.z = z
        qx, qy, qz, qw = quaternion_from_rpy(roll, pitch, yaw)
        msg.transform.rotation.x = qx
        msg.transform.rotation.y = qy
        msg.transform.rotation.z = qz
        msg.transform.rotation.w = qw

        self.broadcaster = StaticTransformBroadcaster(self)
        self.broadcaster.sendTransform(msg)
        self.get_logger().info(
            f"static TF {parent} -> {child}: "
            f"xyz=({x:.3f}, {y:.3f}, {z:.3f}) rpy=({roll:.3f}, {pitch:.3f}, {yaw:.3f}) rad"
        )


def main(args=None):
    rclpy.init(args=args)
    node = CameraStaticTf()
    try:
        rclpy.spin(node)
    except KeyboardInterrupt:
        pass
    finally:
        node.destroy_node()
        rclpy.shutdown()


if __name__ == "__main__":
    main()
