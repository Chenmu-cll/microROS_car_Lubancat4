"""Astra Pro 深度相机 + RTAB-Map 建图/定位 launch。

启动内容：
  1. micro-ROS Agent（可关闭，串口接 STM32 USART1）
  2. Astra Pro 相机（深度对齐到彩色，关闭点云发布以降低 RK3588 负载）
  3. base_link -> camera_link 静态 TF（安装位置可调）
  4. RTAB-Map 视觉里程计 + SLAM（默认无头运行，不启动 RViz / rtabmap_viz）

地图数据库默认保存到 maps/rtabmap.db，运行期间用 scripts/save_map.sh
可以把 2D 栅格保存为 pgm/yaml，并备份数据库。
"""

import os
from pathlib import Path

from ament_index_python.packages import get_package_share_directory
from launch import LaunchDescription
from launch.actions import (
    DeclareLaunchArgument,
    ExecuteProcess,
    IncludeLaunchDescription,
    OpaqueFunction,
)
from launch.launch_description_sources import PythonLaunchDescriptionSource
from launch.substitutions import LaunchConfiguration
from launch_ros.actions import Node


TRUTHY = ("1", "true", "yes", "on")


def _as_bool(context, name):
    return LaunchConfiguration(name).perform(context).strip().lower() in TRUTHY


def _setup(context, *args, **kwargs):
    actions = []

    if _as_bool(context, "start_agent"):
        device = LaunchConfiguration("device").perform(context)
        baud = LaunchConfiguration("baud").perform(context)
        actions.append(
            ExecuteProcess(
                cmd=[
                    "ros2", "run", "micro_ros_agent", "micro_ros_agent",
                    "serial", "--dev", device, "-b", baud,
                ],
                output="screen",
            )
        )

    camera_model = LaunchConfiguration("camera_model").perform(context).strip()
    if not camera_model or camera_model.lower() == "none":
        raise RuntimeError("slam.launch.py 需要 camera_model，例如 camera_model:=astra_pro")

    camera_name = LaunchConfiguration("camera_name").perform(context).strip()
    if not camera_name:
        raise RuntimeError("camera_name 不能为空")
    camera_ns = "/" + camera_name.strip("/")

    camera_launch_dir = os.path.join(get_package_share_directory("diancar_host"), "launch")
    actions.append(
        IncludeLaunchDescription(
            PythonLaunchDescriptionSource(os.path.join(camera_launch_dir, "camera.launch.py")),
            launch_arguments={
                "model": camera_model,
                "camera_name": camera_name,
                # RGB-D SLAM 需要深度对齐到彩色；点云由 RTAB-Map 内部按需生成，不再发布。
                "depth_registration": "true",
                "enable_point_cloud": "false",
                "enable_colored_point_cloud": "false",
                "color_fps": LaunchConfiguration("color_fps").perform(context),
                "depth_fps": LaunchConfiguration("depth_fps").perform(context),
            }.items(),
        )
    )

    base_frame = LaunchConfiguration("base_frame").perform(context).strip()
    camera_frame = LaunchConfiguration("camera_frame").perform(context).strip()
    if not base_frame or not camera_frame:
        raise RuntimeError("base_frame / camera_frame 不能为空")

    actions.append(
        Node(
            package="diancar_host",
            executable="camera_tf",
            name="base_to_camera_tf",
            output="screen",
            parameters=[{
                "frame_id": base_frame,
                "child_frame_id": camera_frame,
                "x": float(LaunchConfiguration("camera_x").perform(context)),
                "y": float(LaunchConfiguration("camera_y").perform(context)),
                "z": float(LaunchConfiguration("camera_z").perform(context)),
                "roll": float(LaunchConfiguration("camera_roll").perform(context)),
                "pitch": float(LaunchConfiguration("camera_pitch").perform(context)),
                "yaw": float(LaunchConfiguration("camera_yaw").perform(context)),
            }],
        )
    )

    database_path = os.path.expanduser(LaunchConfiguration("database_path").perform(context))
    if not database_path:
        raise RuntimeError("database_path 不能为空")
    database_dir = os.path.dirname(os.path.abspath(database_path))
    os.makedirs(database_dir, exist_ok=True)

    new_map = _as_bool(context, "new_map")
    localization = _as_bool(context, "localization")
    if new_map and localization:
        raise RuntimeError("new_map:=true 与 localization:=true 不能同时使用")

    rtabmap_args = LaunchConfiguration("rtabmap_args").perform(context).strip()
    if new_map:
        rtabmap_args = (rtabmap_args + " --delete_db_on_start").strip()

    rtabmap_launch = os.path.join(
        get_package_share_directory("rtabmap_launch"), "launch", "rtabmap.launch.py"
    )
    rt_args = {
        "stereo": "false",
        "depth": "true",
        "rgbd_sync": "true",
        "approx_sync": "true",
        "approx_sync_max_interval": LaunchConfiguration("approx_sync_max_interval").perform(context),
        "approx_rgbd_sync": "true",
        "qos": "2",
        "qos_image": "2",
        "qos_camera_info": "2",
        "frame_id": base_frame,
        "map_frame_id": "map",
        "odom_topic": "odom",
        "publish_tf_map": "true",
        "publish_tf_odom": "true",
        "database_path": database_path,
        "localization": "true" if localization else "false",
        "rgb_topic": f"{camera_ns}/color/image_raw",
        "depth_topic": f"{camera_ns}/depth/image_raw",
        "camera_info_topic": f"{camera_ns}/color/camera_info",
        "map_topic": "/map",
        "rtabmap_viz": "true" if _as_bool(context, "rtabmap_viz") else "false",
        "rviz": "true" if _as_bool(context, "rviz") else "false",
        "rtabmap_args": rtabmap_args,
    }
    actions.append(
        IncludeLaunchDescription(
            PythonLaunchDescriptionSource(rtabmap_launch),
            launch_arguments=rt_args.items(),
        )
    )
    return actions


def generate_launch_description():
    return LaunchDescription(
        [
            DeclareLaunchArgument("device", default_value="/dev/ttyUSB0"),
            DeclareLaunchArgument("baud", default_value="115200"),
            DeclareLaunchArgument("start_agent", default_value="true"),
            DeclareLaunchArgument("camera_model", default_value="astra_pro"),
            DeclareLaunchArgument("camera_name", default_value="camera"),
            DeclareLaunchArgument("color_fps", default_value="30"),
            DeclareLaunchArgument("depth_fps", default_value="30"),
            DeclareLaunchArgument("base_frame", default_value="base_link"),
            DeclareLaunchArgument("camera_frame", default_value="camera_link"),
            DeclareLaunchArgument(
                "camera_x", default_value="0.0",
                description="相机相对 base_link 的 x 偏移（米，前正）",
            ),
            DeclareLaunchArgument("camera_y", default_value="0.0"),
            DeclareLaunchArgument("camera_z", default_value="0.0"),
            DeclareLaunchArgument("camera_roll", default_value="0.0"),
            DeclareLaunchArgument("camera_pitch", default_value="0.0"),
            DeclareLaunchArgument("camera_yaw", default_value="0.0"),
            DeclareLaunchArgument(
                "database_path",
                default_value=str(Path.home() / "lubancat4_host" / "maps" / "rtabmap.db"),
            ),
            DeclareLaunchArgument(
                "new_map", default_value="false",
                description="true: 删除旧数据库重新建图",
            ),
            DeclareLaunchArgument(
                "localization", default_value="false",
                description="true: 只用已有数据库重定位，不再向地图添加节点",
            ),
            DeclareLaunchArgument("rtabmap_viz", default_value="false"),
            DeclareLaunchArgument("rviz", default_value="false"),
            DeclareLaunchArgument(
                "approx_sync_max_interval", default_value="0.2",
                description="彩色/深度时间戳近似同步最大间隔（秒）",
            ),
            DeclareLaunchArgument(
                "rtabmap_args",
                default_value="--Rtabmap/DetectionRate 2 --Reg/Force3DoF true --Grid/FromDepth true",
                description="传给 RTAB-Map 的参数",
            ),
            OpaqueFunction(function=_setup),
        ]
    )
