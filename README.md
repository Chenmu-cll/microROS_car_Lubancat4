# 阿克曼小车：STM32 micro-ROS 固件 + LubanCat4 ROS 2 上位机（Astra Pro SLAM）

本仓库是阿克曼移动机器人项目：

- **下位机固件 `diancar_v13/`**：STM32F407ZGT6 + FreeRTOS + micro-ROS（Serial，USART1），保留 TB6612 电机驱动、速度 PID 控制、JY901 陀螺仪、编码器、OLED，移除循迹，并增加阿克曼转向（PF6 舵机 PWM）与后轮电子差速。
- **上位机 `lubancat4_host/`**：野火 LubanCat4（RK3588，Ubuntu 22.04 arm64，ROS 2 Humble）上的 micro-ROS Agent、奥比中光 Astra Pro 深度相机驱动、键盘遥控、状态监控，以及 RTAB-Map 深度相机 SLAM 建图/定位。

## 仓库结构

```text
26/
├── README.md                     # 本文件
├── LICENSE                       # 本项目自有代码的 MIT 许可证
├── THIRD_PARTY_NOTICES.md        # 第三方组件来源与许可证说明
├── diancar_v13/                  # STM32F407ZGT6 micro-ROS 阿克曼小车固件
│   ├── Core/                     # HAL 外设、FreeRTOS 任务、micro-ROS 应用
│   ├── Middlewares/              # FreeRTOS / CMSIS-RTOS2
│   ├── micro_ros_stm32cubemx_utils/  # micro-ROS STM32 工具与预编译静态库
│   ├── user/                     # 电机、PID、JY901、OLED、阿克曼舵机代码
│   ├── docs/DIANCAR_MICROROS.md  # 固件集成、编译、烧录与验证说明
│   ├── MDK-ARM/                  # Keil 工程文件（仅保留工程配置）
│   └── CMakeLists.txt / CMakePresets.json
├── lubancat4_host/               # LubanCat4 ROS 2 上位机部署包
│   ├── scripts/                  # 安装、编译、启动、建图、保存地图脚本
│   ├── src/diancar_host/         # 遥控、监控、相机静态 TF、SLAM launch
│   ├── src/ros2_astra_camera/    # Orbbec Astra Pro ROS 2 驱动
│   ├── src/micro-ROS-Agent/      # micro-ROS Agent 源码
│   ├── src/micro_ros_msgs/       # Agent 依赖消息包
│   ├── docs/LUBANCAT4_ROS2_HOST.md
│   └── README.md
```

## 系统架构

```text
LubanCat4（RK3588，Ubuntu 22.04 arm64，ROS 2 Humble）
  ├─ Astra Pro 深度相机 -> astra_camera（彩色 / 深度 / CameraInfo）
  ├─ RTAB-Map -> 视觉里程计 + RGB-D SLAM（/map、/rtabmap/cloud_map）
  ├─ diancar_host -> 键盘遥控、状态监控、base_link->camera_link 静态 TF
  └─ micro_ros_agent <── USB-TTL，USART1，115200 8N1 ──> STM32F407ZGT6
                                                           ├─ FreeRTOS
                                                           ├─ TB6612 电机 + 编码器速度 PID
                                                           ├─ JY901 陀螺仪 / UART5
                                                           ├─ OLED 显示
                                                           └─ 阿克曼舵机 PF6 / TIM10_CH1
```

### 下位机 ROS 2 接口

节点名：`/stm32f407_node`

| 话题 | 方向 | 类型 | 含义 |
|---|---|---|---|
| `/microROS_int32` | MCU → 上位机 | `std_msgs/Int32` | Yaw × 100，单位 0.01°（12345 = 123.45°） |
| `/microROS_encoder_left` | MCU → 上位机 | `std_msgs/Int32` | 左编码器 20 ms 脉冲计数 |
| `/microROS_encoder_right` | MCU → 上位机 | `std_msgs/Int32` | 右编码器 20 ms 脉冲计数 |
| `/microROS_cmd` | 上位机 → MCU | `std_msgs/Int32` | `0` 停车；`1..400` 前进基础 PWM；大于 400 按 400 限幅；负值不是倒车 |
| `/microROS_steer` | 上位机 → MCU | `std_msgs/Int32` | 前轮目标转角（度，左正，默认限幅 ±15°）；`0` 回中 |

固件通过中断在 USART1 上收发 micro-ROS 数据；micro-ROS 任务、20 ms 控制任务和 100 ms OLED 任务由 FreeRTOS 调度。电机命令由订阅回调写入 pending 值，在控制任务中统一应用，避免在通信任务里直接操作电机。

## 快速开始

### 1. 编译并烧录 STM32 固件

需要 ARM GCC、CMake、Ninja（可使用 STM32CubeCLT 或独立工具链）。进入 `diancar_v13` 后以 PowerShell 为例：

```powershell
cd diancar_v13
$clt = "C:\ST\STM32CubeCLT_1.19.0"   # 按实际安装位置修改
$env:Path = "$clt\GNU-tools-for-STM32\bin;$clt\CMake\bin;$clt\Ninja\bin;$env:Path"
cmake --preset Debug
cmake --build build/Debug --parallel
```

生成 `build/Debug/diancar_v13.elf`、`.hex`、`.bin`。确认 `BOOT0=0` 并连接 ST-Link 后烧录（以 STM32CubeProgrammer CLI 为例）：

```powershell
& "$clt\STM32CubeProgrammer\bin\STM32_Programmer_CLI.exe" `
  -c port=SWD mode=UR `
  -w "build\Debug\diancar_v13.hex" -v -rst
```

> 上电测试时先将车轮和舵机架空；舵机中位、方向、限幅需要按实际底盘标定。固件保留了原按键控制逻辑，并支持通过 ROS 话题控制。完整说明见 [`diancar_v13/docs/DIANCAR_MICROROS.md`](diancar_v13/docs/DIANCAR_MICROROS.md) 和 [`diancar_v13/README.md`](diancar_v13/README.md)。

### 2. 部署 LubanCat4 上位机与 SLAM

把 `lubancat4_host` 目录复制到 LubanCat4（例如 `~/lubancat4_host`）：

```bash
cd ~/lubancat4_host

# 安装 ROS 2 Humble（Ubuntu 22.04 arm64；默认使用清华镜像）
bash scripts/install_ros2_humble.sh

# 安装相机、Agent、RTAB-Map 依赖
bash scripts/install_deps.sh

# 编译相机驱动、micro-ROS Agent 和 diancar_host
bash scripts/build_workspace.sh

# 安装 Orbbec udev 规则并加入串口/相机用户组（之后重新登录）
bash scripts/install_permissions.sh
echo 'source ~/lubancat4_host/install/setup.bash' >> ~/.bashrc
```

启动深度相机 SLAM 建图：

```bash
# 终端 1：Agent + Astra Pro + RTAB-Map（无头模式）
bash scripts/run_slam.sh /dev/ttyUSB0 115200 astra_pro

# 终端 2：低速遥控（先架空车轮确认舵机和电机方向）
bash scripts/run_teleop.sh

# 终端 3：走完路线后保存数据库与 2D 地图
bash scripts/save_map.sh my_map
```

保存结果默认位于 `maps/`：`my_map.db`、`my_map.pgm`、`my_map.yaml`。重建图、已有地图定位、相机安装位置 `camera_x/y/z/roll/pitch/yaw`、排错方法等详见 [`lubancat4_host/README.md`](lubancat4_host/README.md) 和 [`lubancat4_host/docs/LUBANCAT4_ROS2_HOST.md`](lubancat4_host/docs/LUBANCAT4_ROS2_HOST.md)。

> 当前状态：固件已在本车完成编译和 micro-ROS 基本通信验证；上位机部署包已在 WSL2 Ubuntu 22.04 + ROS 2 Humble 下完成包编译与 launch 参数/脚本检查，实体 LubanCat4 与 Astra Pro 上板仍需按文档验收。当前 SLAM 仅使用相机图像，尚未融合编码器/IMU，也没有接入 Nav2 路径规划。

## 硬件与接线要点

- **下位机**：STM32F407ZGT6、TB6612 电机驱动、阿克曼底盘（R5 系列）、JY901 陀螺仪、编码器、OLED。
- **转向舵机**：PF6（TIM10_CH1，50 Hz PWM，500~2500 µs，中位默认 1500 µs）；默认转角 ±15°，左转为正。
- **micro-ROS 串口**：USART1，PA9=TX、PA10=RX，115200 8N1；USB-TTL 为 3.3 V，TX/RX 交叉，GND 共地。
- **JY901**：UART5，9600；沿用原工程配置。
- **相机**：Astra Pro 接 LubanCat4 的 USB 3.0 接口；驱动使用随源码附带的 arm64 OpenNI2 运行库，不使用 x86_64 版本。
- **供电**：先接控制板和舵机，架空轮胎标定中位/方向/限幅后再给电机供电；具体步骤见固件文档。

## 许可证与第三方组件

- 本项目自有代码采用 MIT License，见 [`LICENSE`](LICENSE)。
- 仓库内含 micro-ROS STM32 工具、micro-ROS Agent、micro_ros_msgs、ros2_astra_camera 及 OpenNI2 运行库等第三方组件，来源、提交版本和许可证见 [`THIRD_PARTY_NOTICES.md`](THIRD_PARTY_NOTICES.md)；各第三方目录内也保留了上游 LICENSE/说明文件。
