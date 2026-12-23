import os
import xml.etree.ElementTree as ET

from ament_index_python.packages import get_package_share_directory
from launch import LaunchDescription
from launch.actions import DeclareLaunchArgument, IncludeLaunchDescription, OpaqueFunction
from launch.launch_description_sources import XMLFileLaunchDescriptionSource
from launch.substitutions import LaunchConfiguration

MODEL_TO_FILE = {
    "astra": "astra.launch.xml",
    "astra_pro": "astra_pro.launch.xml",
    "astra_pro_plus": "astro_pro_plus.launch.xml",  # upstream filename has this typo
    "dabai_dc1": "dabai_dc1.launch.xml",
    "dabai_dcw": "dabai_dcw.launch.xml",
    "dabai_dw": "dabai_dw.launch.xml",
    "dabai_pro": "dabai_pro.launch.xml",
    "dabai_u3": "dabai_u3.launch.xml",
    "deeyea": "deeyea.launch.xml",
    "embedded_s": "embedded_s.launch.xml",
    "embedded_u3": "embedded_u3.launch.xml",
    "gemini": "gemini.launch.xml",
    "gemini_e": "gemini_e.launch.xml",
    "gemini_e_lite": "gemini_e_lite.launch.xml",
    "stereo_s": "stereo_s.launch.xml",
    "stereo_s_u3": "stereo_s_u3.launch.xml",
}

PASS_THROUGH_ARGS = [
    "camera_name",
    "enable_point_cloud",
    "enable_colored_point_cloud",
    "depth_registration",
    "color_fps",
    "depth_fps",
]


def _setup(context, *args, **kwargs):
    model = LaunchConfiguration("model").perform(context).strip()
    launch_file = LaunchConfiguration("launch_file").perform(context).strip()
    if not launch_file:
        launch_file = MODEL_TO_FILE.get(model, "")
    if not launch_file:
        choices = ", ".join(sorted(MODEL_TO_FILE))
        raise RuntimeError(f"未知 camera model '{model}'，可选: {choices}；或用 launch_file:=xxx.launch.xml 指定")

    share = get_package_share_directory("astra_camera")
    path = os.path.join(share, "launch", launch_file)
    if not os.path.isfile(path):
        raise RuntimeError(f"找不到相机 launch 文件: {path}")

    # 不同型号的上游 launch 文件声明的参数不完全一样，只传它实际支持的参数。
    declared = {
        element.attrib.get("name")
        for element in ET.parse(path).getroot().iter("arg")
    }
    launch_args = {
        name: LaunchConfiguration(name).perform(context)
        for name in PASS_THROUGH_ARGS
        if name in declared
    }
    return [
        IncludeLaunchDescription(
            XMLFileLaunchDescriptionSource(path),
            launch_arguments=launch_args.items(),
        )
    ]


def generate_launch_description():
    return LaunchDescription(
        [
            DeclareLaunchArgument(
                "model",
                default_value="astra_pro",
                description="astra / astra_pro / astra_pro_plus / 其他上游支持型号",
            ),
            DeclareLaunchArgument("launch_file", default_value=""),
            DeclareLaunchArgument("camera_name", default_value="camera"),
            DeclareLaunchArgument("enable_point_cloud", default_value="true"),
            DeclareLaunchArgument("enable_colored_point_cloud", default_value="false"),
            DeclareLaunchArgument("depth_registration", default_value="false"),
            DeclareLaunchArgument("color_fps", default_value="30"),
            DeclareLaunchArgument("depth_fps", default_value="30"),
            OpaqueFunction(function=_setup),
        ]
    )
