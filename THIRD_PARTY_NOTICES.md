# Third-Party Components

本仓库包含以下第三方开源组件（及其必要修改）。各组件版权归原作者所有，并遵循其各自的许可证；本仓库根目录的 MIT License 仅适用于本项目自有代码。

| 目录 | 上游仓库 | 版本/提交 | 许可证与说明 |
|---|---|---|---|
| `diancar_v13/micro_ros_stm32cubemx_utils/` | https://github.com/micro-ROS/micro_ros_stm32cubemx_utils | `bd531b273c1bcd070b3143c5642128ec75a6f04e` | Apache-2.0（见该目录 `LICENSE` / `NOTICE` / `3rd-party-licenses.txt`）。本地修改了 `extra_sources/microros_transports/it_transport.c` 和 `microros_static_library/library_generation/library_generation.sh`，并包含为 STM32F407 预先生成的 `microros_static_library/libmicroros/` 静态库和头文件。 |
| `lubancat4_host/src/micro-ROS-Agent/` | https://github.com/micro-ROS/micro-ROS-Agent | `7c1290ece7b9ec324957b0a886d5d4e2b12be130` | Apache-2.0（见该目录 `LICENSE`）。 |
| `lubancat4_host/src/micro_ros_msgs/` | https://github.com/micro-ROS/micro_ros_msgs | `c9062eb3860d16c1bff1423923de3b0956fd4734` | Apache-2.0（见该目录 `LICENSE`）。 |
| `lubancat4_host/src/ros2_astra_camera/` | https://github.com/orbbec/ros2_astra_camera | `f7e71d9ce806e788cb48d8580aac2c778fba4214` | README 声明 Apache-2.0；其中 `astra_camera/openni2_redist/` 为 Orbbec OpenNI2 运行库（包含 arm64 `libOpenNI2.so` 及驱动），受其上游客端许可约束。 |

`lubancat4_host/src/diancar_host/` 和 `diancar_v13/` 中的本项目自有代码使用根目录 MIT License。
