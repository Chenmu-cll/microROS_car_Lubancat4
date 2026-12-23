# LubanCat4 ROS 2 上位机部署包（STM32 micro-ROS 小车 + Astra Pro SLAM）

目标板卡：野火 LubanCat4（RK3588，Ubuntu 22.04 arm64，ROS 2 Humble）。
相机：奥比中光 **Astra Pro**。
下位机：STM32F407 阿克曼小车，micro-ROS Serial（USART1，115200）。
建图：Astra Pro 深度相机 + RTAB-Map（视觉里程计 + 深度投影 2D/3D 栅格）。

## 快速开始

把整个 `lubancat4_host` 目录拷到板子上，例如 `~/lubancat4_host`，然后：

```bash
cd ~/lubancat4_host

# 1. 安装 ROS 2 Humble（Ubuntu 22.04 arm64，默认走清华镜像）
bash scripts/install_ros2_humble.sh

# 2. 安装相机和 micro-ROS Agent 编译依赖
bash scripts/install_deps.sh

# 3. 编译相机驱动、Agent 和上位机控制包
bash scripts/build_workspace.sh

# 4. 安装 Orbbec udev 规则、串口权限
bash scripts/install_permissions.sh

# 重新登录 SSH 或重新打开终端后
echo 'source ~/lubancat4_host/install/setup.bash' >> ~/.bashrc
source ~/.bashrc
```

详细步骤、接线、验收和故障排查请看：

```text
docs/LUBANCAT4_ROS2_HOST.md
```

## 目录说明

```text
lubancat4_host/
├── src/
│   ├── ros2_astra_camera/     # 完整 ROS2 相机驱动（orbbec/ros2_astra_camera）
│   ├── micro-ROS-Agent/       # humble 分支，源码编译（arm64 无现成 apt 包）
│   ├── micro_ros_msgs/        # Agent 依赖消息包
│   └── diancar_host/          # 键盘控制、状态监控、相机/建图 launch、静态 TF 节点
├── scripts/
│   ├── install_ros2_humble.sh
│   ├── install_deps.sh
│   ├── build_workspace.sh
│   ├── install_permissions.sh
│   ├── run_agent.sh
│   ├── run_camera.sh
│   ├── run_bringup.sh
│   ├── run_slam.sh
│   ├── save_map.sh
│   ├── run_teleop.sh
│   ├── run_monitor.sh
│   └── check_host.sh
└── docs/
    └── LUBANCAT4_ROS2_HOST.md
```

## 运行

```bash
# 板卡自检
bash scripts/check_host.sh

# 终端 1：启动 micro-ROS Agent 和 Astra Pro 相机
bash scripts/run_bringup.sh /dev/ttyUSB0 115200 astra_pro

# 终端 2：键盘控制（先架空车轮，低速测试）
bash scripts/run_teleop.sh

# 终端 3：查看 Yaw / 编码器
bash scripts/run_monitor.sh
```

## 深度相机 SLAM 建图（RTAB-Map）

`install_deps.sh` 会自动安装 `ros-humble-rtabmap-launch`、
`ros-humble-rtabmap-sync` 和 `ros-humble-nav2-map-server`。建图时用
`run_slam.sh` 代替 `run_bringup.sh`（不要同时运行两个）：

```bash
# 终端 1：首次启动 Agent + Astra Pro + RTAB-Map 建图
# 默认加载/创建 maps/rtabmap.db，地图/数据库都在 maps/ 目录下
bash scripts/run_slam.sh /dev/ttyUSB0 115200 astra_pro

# 终端 2：低速遥控小车走完整路线（先架空车轮测试）
bash scripts/run_teleop.sh

# 终端 3：地图走完后保存 2D 栅格和数据库快照
bash scripts/save_map.sh my_map
# 生成 maps/my_map.pgm、maps/my_map.yaml、maps/my_map.db
```

常用选项：

```bash
# 删除旧数据库，从头建新图（旧的 maps/rtabmap.db 会被覆盖，先保存/备份）
bash scripts/run_slam.sh /dev/ttyUSB0 115200 astra_pro true

# 使用已有数据库只做定位，不再向地图添加节点
LOCALIZATION=true bash scripts/run_slam.sh /dev/ttyUSB0 115200 astra_pro

# Agent 已经在 run_agent.sh 里启动时，SLAM 启动不再重复拉起 Agent
START_AGENT=false bash scripts/run_slam.sh /dev/ttyUSB0 115200 astra_pro
```

建图默认以无头模式运行（不启动 RViz / rtabmap_viz），相机输出
`/camera/color/image_raw`、`/camera/depth/image_raw`（深度已对齐到彩色），
SLAM 发布 `/map`、`/rtabmap/cloud_map`、`/rtabmap/grid_map` 等话题和
TF `map -> odom -> base_link -> camera_link -> camera_color_optical_frame`。
详细参数、验收和排错见 `docs/LUBANCAT4_ROS2_HOST.md` 第 10 节。

也可以分开启动：

```bash
bash scripts/run_agent.sh /dev/ttyUSB0 115200
bash scripts/run_camera.sh astra_pro
```

## 关于相机源码

如果你手头有旧版 ROS 1（catkin）的 Astra 源码或 **x86_64** 的
OpenNI2 二进制包，它们都不能直接用于 LubanCat4 的 **arm64 + ROS 2 Humble**。

本包使用的是 Orbbec 官方 ROS 2 仓库：

```text
https://github.com/orbbec/ros2_astra_camera
commit f7e71d9ce806e788cb48d8580aac2c778fba4214
```

仓库里的 `astra_camera/openni2_redist/arm64/` 已经带有 arm64 的
`libOpenNI2.so` 和相机驱动库，因此不需要把 x64 的 OpenNI2 装上板子。

## 已知限制

- 当前 STM32 固件的 `/microROS_cmd` 只支持 `0` 停车、`1..400` 前进基础 PWM，
  没有倒车命令；上位机键盘控制也按这个限制实现。
- 已加入 Astra Pro + RTAB-Map 深度相机 SLAM 建图/定位；还没有接入
  Nav2 路径规划、视觉避障或自动作业节点。
- 还没有在实体 LubanCat4 和实体 Astra Pro 上执行过本部署包，
  首次上板时按文档逐项验收。
