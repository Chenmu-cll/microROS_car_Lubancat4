import os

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


def _setup(context, *args, **kwargs):
    actions = []
    start_agent = LaunchConfiguration("start_agent").perform(context).lower() not in ("0", "false", "no")
    start_camera = LaunchConfiguration("start_camera").perform(context).lower() not in ("0", "false", "no")
    camera_model = LaunchConfiguration("camera_model").perform(context).strip()
    device = LaunchConfiguration("device").perform(context)
    baud = LaunchConfiguration("baud").perform(context)

    if start_agent:
        actions.append(
            ExecuteProcess(
                cmd=[
                    "ros2", "run", "micro_ros_agent", "micro_ros_agent",
                    "serial", "--dev", device, "-b", baud,
                ],
                output="screen",
            )
        )

    if start_camera and camera_model.lower() != "none":
        launch_dir = os.path.join(get_package_share_directory("diancar_host"), "launch")
        launch_args = {
            "model": camera_model,
            "camera_name": LaunchConfiguration("camera_name").perform(context),
        }
        actions.append(
            IncludeLaunchDescription(
                PythonLaunchDescriptionSource(os.path.join(launch_dir, "camera.launch.py")),
                launch_arguments=launch_args.items(),
            )
        )
    return actions


def generate_launch_description():
    return LaunchDescription(
        [
            DeclareLaunchArgument("device", default_value="/dev/ttyUSB0"),
            DeclareLaunchArgument("baud", default_value="115200"),
            DeclareLaunchArgument("start_agent", default_value="true"),
            DeclareLaunchArgument("start_camera", default_value="true"),
            DeclareLaunchArgument(
                "camera_model",
                default_value="none",
                description="none/none=不启动相机；astra/astra_pro/astra_pro_plus 等",
            ),
            DeclareLaunchArgument("camera_name", default_value="camera"),
            OpaqueFunction(function=_setup),
        ]
    )
