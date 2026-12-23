import os
from glob import glob
from setuptools import find_packages, setup

package_name = "diancar_host"

setup(
    name=package_name,
    version="0.1.0",
    packages=find_packages(exclude=["test"]),
    data_files=[
        ("share/ament_index/resource_index/packages", ["resource/" + package_name]),
        ("share/" + package_name, ["package.xml"]),
        (os.path.join("share", package_name, "launch"), glob("launch/*.launch.py")),
    ],
    install_requires=["setuptools"],
    zip_safe=True,
    maintainer="diancar",
    maintainer_email="diancar@example.com",
    description="LubanCat4 upper-computer teleop, monitor and RTAB-Map depth SLAM for the Ackermann STM32 micro-ROS car.",
    license="MIT",
    entry_points={
        "console_scripts": [
            "teleop_ackermann = diancar_host.teleop_ackermann:main",
            "status_monitor = diancar_host.status_monitor:main",
            "camera_tf = diancar_host.camera_tf:main",
        ],
    },
)
