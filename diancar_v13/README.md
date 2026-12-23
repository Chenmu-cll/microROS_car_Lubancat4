# diancar_v13 — STM32F407ZGT6 micro-ROS 阿克曼小车固件

基于 STM32F407ZGT6 的阿克曼底盘小车固件，使用 STM32Cube HAL + FreeRTOS + micro-ROS（Serial / USART1），支持通过 ROS 2 话题控制速度与转向，并上报 Yaw 和左右编码器数据。

## 功能与引脚

- **主控**：STM32F407ZGT6，168 MHz。
- **电机驱动**：TB6612（`user/tb6612.c/.h`），两路编码器电机，TIM1 PWM、TIM2/TIM3 编码器。
- **速度控制**：`user/PID.c/.h` 速度闭环 PID；保留原按键控制与匀加速模式。
- **阿克曼转向**：`user/ackermann.c/.h`，舵机接 **PF6 / TIM10_CH1**，50 Hz PWM（500~2500 µs），默认中位 1500 µs、转角 ±15°；可按车辆实测调整 `ackermann.h` 顶部标定宏（中位脉宽、方向、每度脉宽、轴距/轮距、电子差速开关）。
- **JY901 陀螺仪**：`user/jy_read.c/.h`、`user/jy_turn.c/.h`、`user/wit_c_sdk.c`，UART5，9600。
- **OLED**：`user/OLED.c/.h` 状态显示。
- **micro-ROS 串口**：USART1，PA9=TX、PA10=RX，115200 8N1，中断收发。
- **已移除循迹功能**：不再调用灰度传感器和 `track_line()`；原 `user/gwIIC.c/.h` 保留为未参与编译的历史参考文件。

## FreeRTOS 任务

| 任务 | 栈（字节） | 优先级 | 周期/内容 |
|---|---:|---|---|
| `microRos` | 12000 | Normal | micro-ROS Agent 连接、100 ms 发布传感器数据、订阅命令 |
| `control` | 3072 | AboveNormal | 扫描按键、20 ms 读取/清零编码器、`jy_turn_update()`、`delay_control()`（内部 20 ms 控制周期） |
| `oled` | 2048 | BelowNormal | 100 ms 刷新 OLED |

HAL 时基使用 TIM6；SysTick/PendSV/SVC 由 FreeRTOS 接管。

## ROS 2 接口

节点：`/stm32f407_node`

| 话题 | 方向 | 类型 | 说明 |
|---|---|---|---|
| `/microROS_int32` | 发布 | `std_msgs/Int32` | Yaw × 100（0.01°） |
| `/microROS_encoder_left` | 发布 | `std_msgs/Int32` | 左编码器 20 ms 脉冲计数 |
| `/microROS_encoder_right` | 发布 | `std_msgs/Int32` | 右编码器 20 ms 脉冲计数 |
| `/microROS_cmd` | 订阅 | `std_msgs/Int32` | `0` 停车，`1..400` 前进基础 PWM，超过 400 限幅 |
| `/microROS_steer` | 订阅 | `std_msgs/Int32` | 目标转角（度），左正，默认 ±15°；`0` 回中 |

## 编译

需要 ARM GCC、CMake、Ninja。以 STM32CubeCLT 1.19.0 为例（PowerShell，路径按本机修改）：

```powershell
$clt = "C:\ST\STM32CubeCLT_1.19.0"
$env:Path = "$clt\GNU-tools-for-STM32\bin;$clt\CMake\bin;$clt\Ninja\bin;$env:Path"
cmake --preset Debug
cmake --build build/Debug --parallel
```

产物位于 `build/Debug/`：`diancar_v13.elf`、`diancar_v13.hex`、`diancar_v13.bin`。使用 Keil MDK 时打开 `MDK-ARM/diancar_v13.uvprojx`（需要本机 Keil 环境；构建输出文件已从仓库排除）。

## 烧录

确认 `BOOT0=0`，连接 ST-Link，然后运行：

```powershell
& "$clt\STM32CubeProgrammer\bin\STM32_Programmer_CLI.exe" `
  -c port=SWD mode=UR `
  -w "build\Debug\diancar_v13.hex" -v -rst
```

如果 `mode=UR` 连接失败，可改用 `-c port=SWD freq=4000`。也可以用 STM32CubeProgrammer 图形界面或 STM32CubeIDE 通过 SWD 下载。

## 上电测试顺序

1. 先用 USB-TTL 连接 PA9/PA10/GND（TX/RX 交叉），启动 micro-ROS Agent，确认 `/stm32f407_node` 和五个话题出现。
2. **先断开电机动力电**，只给控制板和舵机供电，按文档标定舵机中位（1500 µs）、方向和 ±15° 限幅（轮胎离地、舵机不带负载）。
3. 给电机供电、车轮架空，发送 `/microROS_cmd` `0` 确认停车，再小 PWM 前进并测试 `/microROS_steer` 左右转向，确认后轮差速方向正确。
4. 确认无误后再落地低速行驶。

完整集成说明、微 ROS Agent 命令和标定步骤见 [`docs/DIANCAR_MICROROS.md`](docs/DIANCAR_MICROROS.md)。

## 说明

- `micro_ros_stm32cubemx_utils/microros_static_library/libmicroros/` 内置了为本工程生成的预编译静态库和头文件，可直接链接；重新生成静态库需要具备 ROS 2 Humble 环境。
- 原 Keil 工程的对象文件、构建日志和本机 IDE 配置不纳入版本管理；烧录/编译产物由本地工具链重新生成。
- 第三方组件来源和许可证见仓库根目录 [`THIRD_PARTY_NOTICES.md`](../THIRD_PARTY_NOTICES.md)。
