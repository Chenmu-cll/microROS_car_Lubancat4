# diancar_v13 + FreeRTOS + micro-ROS

集成说明，对应仓库中的 `diancar_v13/` 目录（STM32F407ZGT6 阿克曼小车工程）。

## 1. 保留/移除的功能

保留：
- 电机驱动 `user/tb6612.c/.h`（TB6612、TIM1 PWM、方向控制）
- 电机控制 `user/tb6612.c`、`user/PID.c/.h`（速度环、匀加速模式、按键控制）
- JY901 陀螺仪 `user/jy_read.c/.h`、`user/jy_turn.c/.h`、`user/wit_c_sdk.c`
- 编码器 TIM2/TIM3、OLED 显示
- 阿克曼转向 `user/ackermann.c/.h`（PF6 舵机）

移除/停用循迹：
- `Core/Src/main.c` 中不再调用 `GW_GRAY_Init()`、`GW_GRAY_DigtalDatas_Read()`、`track_line()`
- `user/PID.h/.c` 中删除 `track_line`、`Yaw_measure`、`yaw_PD_value` 及转向 PID
- `Core/Inc/bsp.h` 中删除 `gwIIC.h`、灰度传感器 extern 和 `Yaw_measure`
- `user/gwIIC.c/.h` 文件仍在目录中，但已从 CMake 构建中排除且不再被调用；确认不需要后可以删除

## 2. FreeRTOS 与 micro-ROS 任务

`Core/Src/freertos.c` 创建三个任务：

| 任务 | 栈（字节） | 优先级 | 周期/内容 |
|---|---:|---|---|
| `microRos` | 12000 | Normal | micro-ROS agent 连接、100 ms 发布传感器数据、订阅命令 |
| `control` | 3072 | AboveNormal | 1 ms 扫描按键；20 ms 读取/清零编码器；每轮 `jy_turn_update()`、`delay_control()`（内部20 ms控制周期） |
| `oled` | 2048 | BelowNormal | 100 ms 刷新 OLED |

`main.c` 在 `osKernelInitialize()` 后调用 `MX_FREERTOS_Init()`、`microros_uart_irq_enable()`、`osKernelStart()`。

HAL 时基改为 TIM6（`Core/Src/stm32f4xx_hal_timebase_tim.c` + `TIM6_DAC_IRQHandler` + `HAL_TIM_PeriodElapsedCallback`），`stm32f4xx_it.c` 不再定义 SysTick/PendSV/SVC，由 FreeRTOS 提供。

## 3. 引脚与串口

- **micro-ROS 传输**：USART1，PA9=TX、PA10=RX，115200 8N1，中断接收
- **JY901**：UART5，9600（沿用原工程 `usart.c` / `jy_read.c` 配置）
- **SWD 烧录**：ST-Link 的 SWDIO/SWCLK/GND/3V3 接对应调试口，`BOOT0=0`
- USB-TTL 的 RX 接 PA9，TX 接 PA10，GND 与小车共地

`Core/Src/microros_uart.c` 手动初始化 USART1（原 `.ioc` 只有 UART5，`usart.c` 的 `HAL_UART_MspInit` 没有 USART1 分支）。`jy_read.c` 的 `HAL_UART_RxCpltCallback` 同时分发 UART5（JY901）和 USART1（micro-ROS）。

## 4. micro-ROS 话题

节点名：`/stm32f407_node`

| 话题 | 方向 | 类型 | 含义 |
|---|---|---|---|
| `/microROS_int32` | MCU→PC | `std_msgs/Int32` | Yaw × 100（单位 0.01°，例如 12345 = 123.45°） |
| `/microROS_encoder_left` | MCU→PC | `std_msgs/Int32` | 左编码器 20 ms 脉冲计数 |
| `/microROS_encoder_right` | MCU→PC | `std_msgs/Int32` | 右编码器 20 ms 脉冲计数 |
| `/microROS_cmd` | PC→MCU | `std_msgs/Int32` | `0` 停车；`1..400` 基础 PWM；大于400按400限幅 |
| `/microROS_steer` | PC→MCU | `std_msgs/Int32` | 前轮目标转角（度，左为正，限幅 ±15°）；`0` 回中 |

命令由订阅回调只写入 `tb6612.c` 的 pending 值，实际应用在 20 ms `delay_control()` 中，避免在 micro-ROS 任务里直接操作电机。正 PWM 命令会退出匀加速模式、使能电机并设置基础 PWM；`0` 会停车并复位控制状态。

### 4.1 阿克曼转向说明

小车已按 R5 阿克曼底盘修改：

- 舵机接 **PF6**，使用 **TIM10_CH1（AF3）**，手动初始化 50 Hz PWM（20 ms 周期），脉宽 500~2500 us。
- 舵机中位默认 1500 us；转角范围 ±15°，`+` 为左转、`-` 为右转。
- `user/ackermann.c` 负责舵机 PWM 和电子差速；`user/ackermann.h` 顶部是可标定宏：
  - `SERVO_PWM_NEUTRAL_US`：中位脉宽
  - `SERVO_DIRECTION`：转向反了改成 `-1.0f`
  - `SERVO_US_PER_DEG`：舵机每度脉宽
  - `ACKERMANN_MAX_STEER_DEG`：最大转角
  - `ACKERMANN_WHEELBASE_M` / `ACKERMANN_TRACK_M`：轴距/后轮轮距，默认按手册取 0.112 m / 0.164 m，请用实测值修正
  - `ACKERMANN_DIFF_ENABLE`：默认 1，后轮按转向角做电子差速；置 0 可关闭差速

控制时序：`/microROS_steer` 回调只写 pending，`delay_control()` 的 20 ms 循环调用 `Ackermann_SetSteeringAngle()` 更新 TIM10 CCR；速度命令按阿克曼运动学把左/右后轮目标分配为内外轮不同速度后进入速度 PID。

**舵机标定步骤（必须先做，且轮胎悬空）：**

1. 通电前断开电机动力电，只给控制板和舵机供电，舵机不要带负载。
2. 上电后确认舵机停在 1500 us 中位；如有偏移，修改 `SERVO_PWM_NEUTRAL_US` 后重新编译。
3. 保持车辆停止（不要发送正的速度命令，必要时先发 `/microROS_cmd` `0`），再发送 `/microROS_steer` `5`，观察前轮是否向 **左** 转；若方向相反，把 `SERVO_DIRECTION` 改成 `-1.0f`。
4. 发送 `0` 应回中，发送 `-5` 应向右转；确认方向和中位后再逐步测试 ±15°。若角度偏大/偏小，调整 `SERVO_US_PER_DEG`；确认机械不顶死后再落地。
5. 用 `/microROS_cmd` 0 停车并回中；正式行驶时先低速，确认后轮左右方向与转弯方向一致。

## 5. 编译

需要 ARM GCC、CMake 和 Ninja（可以使用 STM32CubeCLT 或独立安装的工具链）。下面以 STM32CubeCLT 1.19.0 的默认安装路径为例；如果你的安装位置不同，请修改 `$clt`：

```powershell
cd diancar_v13
$clt = "C:\ST\STM32CubeCLT_1.19.0"
$env:Path = "$clt\GNU-tools-for-STM32\bin;$clt\CMake\bin;$clt\Ninja\bin;$env:Path"
cmake --preset Debug
cmake --build build/Debug --parallel
```

产物：
- `build/Debug/diancar_v13.elf`
- `build/Debug/diancar_v13.hex`
- `build/Debug/diancar_v13.bin`

最近一次编译结果（含阿克曼舵机）供参考：退出码 0；RAM 约 94144 B / 128 KB，FLASH 约 111904 B / 1 MB。警告主要来自原 `wit_c_sdk.c`、`usart.c` 以及 micro-ROS API 的未使用返回值，不影响链接。`user/ackermann.c` 由 CMake 自动纳入构建。

## 6. 烧录

确保 `BOOT0=0`，连接 ST-Link 后：

```powershell
& "$clt\STM32CubeProgrammer\bin\STM32_Programmer_CLI.exe" `
  -c port=SWD mode=UR `
  -w "build\Debug\diancar_v13.hex" -v -rst
```

若 `mode=UR` 无法连接，改用 `-c port=SWD freq=4000`。烧录 `.bin` 时需指定起始地址 `0x08000000`；用 `.hex` 不需要额外地址。

也可用 STM32CubeIDE / STM32CubeProgrammer 图形界面连接 SWD，打开 `.hex` 或 `.elf` 后下载并复位。

烧录前请确认 ST-Link 已连接、驱动正常、`BOOT0=0`；若提示 `No debug probe detected`，检查调试器连接和 USB 驱动。上电后按第 8 节的上板验证顺序先确认舵机中位/方向和电机转向，再落地行驶。

## 7. 启动 micro-ROS agent（WSL2）

在安装了 ROS 2 Humble 和 `micro_ros_agent` 的 Linux 主机（或 WSL2 Ubuntu 22.04，通过 usbipd 把 CH340 USB-TTL 接进 WSL）上：

```bash
source /opt/ros/humble/setup.bash
ros2 run micro_ros_agent micro_ros_agent serial --dev /dev/ttyUSB0 -b 115200
```

如果 `micro_ros_agent` 是手动安装在自定义目录，请用实际的可执行文件路径；LubanCat4 上位机仓库中已提供 `lubancat4_host/scripts/run_agent.sh` 和 `run_slam.sh`，可直接使用。

常用检查命令：

```bash
ros2 node list
ros2 topic list
ros2 topic echo /microROS_int32
ros2 topic echo /microROS_encoder_left
ros2 topic echo /microROS_encoder_right
# 发送基础 PWM=120
ros2 topic pub --once /microROS_cmd std_msgs/msg/Int32 "{data: 120}"
# 左转 8°（先悬空测试舵机）
ros2 topic pub --once /microROS_steer std_msgs/msg/Int32 "{data: 8}"
# 舵机回中
ros2 topic pub --once /microROS_steer std_msgs/msg/Int32 "{data: 0}"
# 停车
ros2 topic pub --once /microROS_cmd std_msgs/msg/Int32 "{data: 0}"
```

`ros2 topic`/`ros2 node` 若因旧 daemon 超时，可加 `--no-daemon`（`ros2 topic pub --once --no-daemon ...`）。接线后没有 agent 时，micro-ROS 任务会持续重试，但电机控制和 OLED 任务仍会运行。

## 8. 上板验证顺序

1. 先不接电机电源，只接控制板 + ST-Link/USB-TTL，烧录并确认 OLED 有显示。
2. 接 USB-TTL 到 PA9/PA10，启动 agent，确认出现 `/stm32f407_node` 和 `/microROS_cmd`、`/microROS_steer`、`/microROS_int32`、编码器左右共五个话题。
3. 确认 `/microROS_int32` 是 Yaw×100、编码器话题有变化。
4. 按上面 4.1 节先标定舵机中位、方向和 ±15° 范围（舵机悬空、轮胎离地）。
5. 给电机供电，但先让轮子悬空，发送 `/microROS_steer` `0` 回中；发送 `/microROS_cmd` `0` 应停转；发送 `50` 观察低速前进，再配合 `/microROS_steer` `±8` 观察左右转弯及后轮差速方向。确认无误后再逐步提高。
6. 需要原按键控制时仍可使用原 PG6/PG7/PG8/PG11 按键逻辑；ROS 命令与按键状态共用电机控制状态机。
