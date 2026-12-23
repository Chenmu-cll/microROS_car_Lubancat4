# LubanCat4 ROS 2 上位机部署文档

## 1. 系统架构

```text
奥比中光 Astra Pro（USB 3.0）
        │
        ▼
野火 LubanCat4（RK3588，Ubuntu 22.04 arm64）
  ROS 2 Humble
  ├─ astra_camera：彩色 / 深度 / 点云 / CameraInfo
  ├─ micro_ros_agent：USB-TTL 串口 ↔ ROS 2 网桥
  ├─ diancar_host：键盘控制 + 状态监控 + 相机静态 TF
  └─ rtabmap：Astra Pro RGB-D 视觉里程计 + SLAM（/map、/rtabmap/cloud_map）
        │  USB-TTL，USART1，115200，8N1
        ▼
STM32F407 阿克曼小车
  ├─ /microROS_cmd      std_msgs/Int32   0 停车，1..400 前进基础 PWM
  ├─ /microROS_steer    std_msgs/Int32   转向角度，左正，±15°
  ├─ /microROS_int32    std_msgs/Int32   Yaw × 100
  ├─ /microROS_encoder_left
  └─ /microROS_encoder_right
```

## 2. 部署前确认

### 2.1 板卡系统

确认 LubanCat4 上运行的是 Ubuntu 22.04 arm64。如果板子还是其他系统，
请先用野火提供的 Ubuntu 22.04 arm64（RK3588）镜像重新烧录，具体烧录方法参考
板卡快速使用手册。刷机前先备份需要的数据。

登录板子（HDMI + 键盘，或 SSH，或板载调试串口）后检查：

```bash
uname -m                 # 应输出 aarch64
. /etc/os-release && echo "$PRETTY_NAME"   # 应包含 Ubuntu 22.04
df -h                    # 建议至少留 8 GB 可用空间
free -h                  # 建议 4 GB 或以上内存，2 GB 版本要降低并行编译度
```

### 2.2 源码选择（重要）

常见的两类旧源码不能直接用于本板：

1. **ROS 1 / catkin** 的 Astra 相机源码（`find_package(catkin)`、`roscpp`、`.launch`）
   - 不能直接用 `colcon` 在 ROS 2 Humble 里编译。
2. **x86_64** 的 OpenNI2 二进制包（`Redist/libOpenNI2.so`、`Tools/NiViewer`）
   - 不能直接在 RK3588（aarch64）上运行。

因此本部署包使用 Orbbec 官方 ROS 2 驱动仓库（`orbbec/ros2_astra_camera`），
commit 为 `f7e71d9ce806e788cb48d8580aac2c778fba4214`。它包含：

- `astra_camera/openni2_redist/arm64/libOpenNI2.so`
- `astra_camera/openni2_redist/arm64/OpenNI2/Drivers/`
- `astra_camera/scripts/56-orbbec-usb.rules`
- `astra_camera_msgs/msg` 和 `srv`

也就是说，arm64 的 OpenNI2 运行库随 ROS 2 驱动源码带在
`src/ros2_astra_camera/astra_camera/openni2_redist/arm64/` 中，
不需要把 x64 的 OpenNI2 安装到板子上。

另外，`micro_ros_agent` 在 Clearpath 的 jammy apt 源中只有 amd64 包，
ROS 2 官方 apt 源也没有 `ros-humble-micro-ros-agent`，所以本包在板子上
从 `micro-ROS-Agent` 的 `humble` 分支和 `micro_ros_msgs` 的 `humble` 分支
源码编译。

## 3. 把部署包拷到板子

在 Windows 上可以用 `scp`（OpenSSH）或者 U 盘拷贝。以 SSH 为例：

```powershell
scp -r .\lubancat4_host <板子用户名>@<板子IP>:~/
```

板子上后续命令都在 `~/lubancat4_host` 目录执行：

```bash
cd ~/lubancat4_host
```

如果板子用户名/路径不同，把下面的 `~/lubancat4_host` 换成实际路径即可。

## 4. 安装 ROS 2 Humble

```bash
bash scripts/install_ros2_humble.sh
```

脚本做的事情：

1. 检查 Ubuntu 22.04（jammy）和架构。
2. 添加 ROS 2 apt 源，默认使用清华镜像：
   `https://mirrors.tuna.tsinghua.edu.cn/ros2/ubuntu`。
3. 安装 `ros-humble-ros-base`、`ros-humble-rqt-image-view`、
   FastRTPS/CycloneDDS RMW、`python3-colcon-common-extensions`、`ros-dev-tools`。
4. 在 `~/.bashrc` 末尾加入：
   ```bash
   source /opt/ros/humble/setup.bash
   ```

说明：

- 脚本使用 `https://mirrors.tuna.tsinghua.edu.cn/rosdistro/ros.key` 作为 GPG key，
  可通过环境变量覆盖：
  ```bash
  ROS_KEY_URL=https://raw.githubusercontent.com/ros/rosdistro/master/ros.key \
    bash scripts/install_ros2_humble.sh
  ```
- 如需换回官方 ROS 源也可以用环境变量：
  ```bash
  ROS_APT_MIRROR=https://packages.ros.org/ros2/ubuntu \
    bash scripts/install_ros2_humble.sh
  ```
- 这个脚本装的是 `ros-base`，不是带完整 GUI 的 `ros-desktop`。
  如果要在板子本地看 RViz2，可以另外安装：
  ```bash
  sudo apt install ros-humble-rviz2
  ```

验证 ROS 2：

```bash
source /opt/ros/humble/setup.bash
ros2 --help
```

新开终端后 ROS 环境会自动生效。

## 5. 安装相机与 micro-ROS Agent 依赖

```bash
bash scripts/install_deps.sh
```

该脚本安装：

- 编译工具：`build-essential cmake git pkg-config`
- 相机依赖：`libgflags-dev libgoogle-glog-dev libusb-1.0-0-dev libeigen3-dev nlohmann-json3-dev`
- ROS 2 相机依赖：`image-geometry`、`camera-info-manager`、`image-transport`、`image-publisher`、`cv-bridge`、`tf2*`、`class-loader`、`rclcpp-components` 等
- micro-ROS Agent 依赖：`fastcdr`、`fastrtps`、`rmw-fastrtps-cpp`、`rmw-fastrtps-shared-cpp`、`rmw-dds-common`、`rosidl-default-generators/runtime` 等
- RTAB-Map SLAM 依赖：`ros-humble-rtabmap-launch`、`ros-humble-rtabmap-sync`、`ros-humble-nav2-map-server`（不安装体积很大的 `ros-humble-rtabmap-ros` 元包）
- `libuvc`：优先通过 Ubuntu 22.04 的 `libuvc-dev` 安装；如果 `pkg-config` 找不到 `libuvc`，脚本会自动从 `https://github.com/libuvc/libuvc.git` 源码编译安装。

下载依赖需要网络；如果使用代理，可以在执行前导出：

```bash
export http_proxy=http://<代理IP>:<端口>
export https_proxy=http://<代理IP>:<端口>
```

## 6. 编译工作空间

```bash
bash scripts/build_workspace.sh
```

编译顺序：

1. `astra_camera_msgs`、`micro_ros_msgs`、`diancar_host`（消息和上位机 Python 包）
2. `astra_camera`（Astra Pro 的 ROS 2 驱动，自动选择 arm64 OpenNI2）
3. `micro_ros_agent`（源码编译，首次会下载 `Micro-XRCE-DDS-Agent v2.4.2`）

默认 `JOBS=2`，限制并行编译数，避免 RK3588 内存不够。内存充裕时可以：

```bash
JOBS=4 bash scripts/build_workspace.sh
```

编译时的注意事项：

- `micro-ROS-Agent` 的 superbuild 会访问
  `https://github.com/eProsima/Micro-XRCE-DDS-Agent.git`，需要网络/代理。
  如果卡在 git clone，先确认板子能访问 GitHub，再设置 `http_proxy/https_proxy` 重试。
- 上游 `astra_camera/CMakeLists.txt` 里把 `CMAKE_BUILD_TYPE` 硬编码为 `Debug`，
  这不会阻止编译，只是生成了调试信息；本部署不会修改上游这份文件。
- 如果 ARM64 的 OpenNI2 找不到，确认编译是在板子上执行的，并检查
  `src/ros2_astra_camera/astra_camera/openni2_redist/arm64/libOpenNI2.so` 存在。

编译完成后，把工作空间加入 bash：

```bash
echo 'source ~/lubancat4_host/install/setup.bash' >> ~/.bashrc
source ~/.bashrc
```

如果部署目录不在 `~/lubancat4_host`，请把上面命令里的路径替换成实际路径。

## 7. 安装 udev 规则和串口权限

```bash
bash scripts/install_permissions.sh
```

该脚本：

- 把 `src/ros2_astra_camera/astra_camera/scripts/56-orbbec-usb.rules` 安装到
  `/etc/udev/rules.d/56-orbbec-usb.rules`
- 执行 `udevadm control --reload-rules` 和 `udevadm trigger`
- 把当前用户加入 `dialout`、`video` 组

**加入用户组后必须重新登录 SSH 或重新打开终端才会生效。**
然后把相机和 USB-TTL 拔插一次，让 udev 规则生效。

## 8. 硬件接线

### 8.1 相机

- Astra Pro 接到 LubanCat4 的 **USB 3.0** 接口（蓝色接口优先）。
- 尽量使用原装或质量好的 USB 线，不要和串口设备共用无源 Hub。
- 如果识别不稳定，给相机使用带外部供电的 USB Hub。

### 8.2 STM32 与 USB-TTL

STM32 小车固件使用 **USART1，115200，8N1**。接线原则：

```text
LubanCat4 USB-TTL         STM32F407
  TX  -------------------->  PA10 (USART1_RX)
  RX  <--------------------  PA9  (USART1_TX)
  GND ---------------------  GND
```

- 使用 3.3V TTL 电平；USB-TTL 的 VCC 不要和 STM32 电源冲突，只接 TX/RX/GND 即可。
- STM32 的 `BOOT0` 保持低电平，程序从主 Flash 启动。
- 板卡与 STM32 小车各自独立供电，但 USB-TTL 的 GND 必须和 STM32 共地。

## 9. 上电验收

### 9.1 环境自检

```bash
bash scripts/check_host.sh
```

检查输出中：

- `uname -m` 为 `aarch64`
- 能找到 `ros2`
- `astra_camera`、`astra_camera_msgs`、`micro_ros_agent`、`micro_ros_msgs`、`diancar_host` 五个包都 OK
- `rtabmap_launch`、`rtabmap_slam`、`rtabmap_sync`、`nav2_map_server` 四个 SLAM 包都 OK（否则先执行 `bash scripts/install_deps.sh`）
- `lsusb` 能看到 Orbbec 设备（VID `2bc5`），Astra Pro 通常会出现 `2bc5:0403`（深度）和 `2bc5:0501`（UVC 彩色）等设备
- `/dev/ttyUSB0` 或 `/dev/ttyACM0` 出现

### 9.2 启动 micro-ROS Agent

先确认 STM32 上电、BOOT0 为低，serial 设备名正确。常见为：

```bash
ls -l /dev/ttyUSB*
```

启动：

```bash
bash scripts/run_agent.sh /dev/ttyUSB0 115200
```

成功时日志会出现 micro-ROS 的 session 建立信息；保持这个终端运行。
如果 STM32 没上电或设备名不对，Agent 会一直重试或报串口错误。

检查话题：

```bash
ros2 topic list | grep microROS
```

应能看到：

```text
/microROS_cmd
/microROS_steer
/microROS_int32
/microROS_encoder_left
/microROS_encoder_right
```

### 9.3 启动 Astra Pro 相机

另一个终端执行：

```bash
bash scripts/run_camera.sh astra_pro
```

这个脚本会调用：

```bash
ros2 launch astra_camera astra_pro.launch.xml camera_name:=camera
```

启动后在第三个终端检查：

```bash
ros2 topic list | grep -i camera
ros2 topic echo /camera/color/camera_info --once
ros2 topic echo /camera/depth/camera_info --once
ros2 service call /camera/get_device_info astra_camera_msgs/srv/GetDeviceInfo "{}"
```

常见相机话题（以 `ros2 topic list` 实际输出为准）：

```text
/camera/color/image_raw
/camera/depth/image_raw
/camera/depth/color/points
/camera/color/camera_info
/camera/depth/camera_info
```

用 `ros2 topic hz /camera/color/image_raw` 和
`ros2 topic hz /camera/depth/image_raw` 检查帧率。如果板子带桌面，也可以：

```bash
ros2 run rqt_image_view rqt_image_view
```

或者安装 `ros-humble-rviz2` 后：

```bash
rviz2
```

### 9.4 一条命令同时启动 Agent 和相机（可选）

```bash
bash scripts/run_bringup.sh /dev/ttyUSB0 115200 astra_pro
```

等价于：

```bash
ros2 launch diancar_host bringup.launch.py \
  device:=/dev/ttyUSB0 baud:=115200 camera_model:=astra_pro
```

如果只想启动 Agent，可把最后的 `astra_pro` 换成 `none`。

### 9.5 启动上位机键盘控制

先在确认安全的前提下把小车驱动轮架空：

```bash
bash scripts/run_teleop.sh
```

按键：

| 按键 | 作用 |
|---|---|
| `w` / `s` | 增加 / 减少前进基础 PWM（默认步长 20，最大 200） |
| `a` / `d` | 左 / 右打方向，默认每步 2°，最大 ±15° |
| `c` | 舵机回中 |
| 空格 / `x` | 停车并回中 |
| `q` | 停车回中并退出 |

`teleop_ackermann` 默认 `max_pwm=200`，如需修改：

```bash
ros2 run diancar_host teleop_ackermann --ros-args -p max_pwm:=300
```

### 9.6 状态监控

另开一个终端：

```bash
bash scripts/run_monitor.sh
```

输出：

```text
yaw=12.34 deg  encoder_left=1024  encoder_right=1008
```

### 9.7 手动话题测试

车轮架空时，也可以不用键盘直接测：

```bash
ros2 topic pub --once /microROS_cmd std_msgs/msg/Int32 "{data: 50}"
ros2 topic pub --once /microROS_steer std_msgs/msg/Int32 "{data: 5}"
```

停止并回中：

```bash
ros2 topic pub --once /microROS_cmd std_msgs/msg/Int32 "{data: 0}"
ros2 topic pub --once /microROS_steer std_msgs/msg/Int32 "{data: 0}"
```

注意：当前 `/microROS_cmd` 是 `0` 到 `400` 的正向 PWM 范围，
负值不是倒车，不要把它当作倒车命令使用。

## 10. 深度相机 SLAM 建图（RTAB-Map）

### 10.1 系统组成与 TF / 话题

```text
Astra Pro（RGB 640x480@30，UVC；深度 OpenNI2）
   │  /camera/color/image_raw、/camera/color/camera_info
   │  /camera/depth/image_raw（depth_registration:=true，对齐到彩色）
   ▼
rtabmap_sync/rgbd_sync（约 0.2 s 内近似同步 RGB + Depth + CameraInfo）
   ▼
rtabmap_odom/rgbd_odometry ──> TF odom -> base_link
   ▼
rtabmap_slam/rtabmap ───────> TF map -> odom，/map、/rtabmap/cloud_map、/rtabmap/grid_map
```

TF 树由三部分组成：

```text
map -> odom -> base_link -> camera_link -> camera_color_frame -> camera_color_optical_frame
                                      └─> camera_depth_frame -> camera_depth_optical_frame
```

- `map -> odom`、`odom -> base_link` 由 RTAB-Map 发布。
- `base_link -> camera_link` 由 `diancar_host` 的 `camera_tf` 节点发布（静态 TF，安装位置可调）。
- `camera_link -> camera_*_frame -> camera_*_optical_frame` 由 `astra_camera` 驱动自身发布。
- 建图默认无头运行：`rtabmap_viz:=false`、`rviz:=false`，适合只通过 SSH 操作板卡。

### 10.2 启动建图

`run_slam.sh` 会同时启动 micro-ROS Agent、Astra Pro 相机、静态 TF 和 RTAB-Map。
不要再同时运行 `run_bringup.sh`，否则 Agent 和相机会重复启动并争抢串口/相机。

```bash
# 终端 1：建图（首次会自动创建 maps/rtabmap.db）
bash scripts/run_slam.sh /dev/ttyUSB0 115200 astra_pro

# 终端 2：遥控小车走完整路线（先架空车轮验证控制，再落地低速走）
bash scripts/run_teleop.sh

# 终端 3：看 Yaw / 编码器
bash scripts/run_monitor.sh

# 终端 4：地图走完后保存（保持终端 1 的 SLAM 在运行）
bash scripts/save_map.sh my_map
```

`save_map.sh` 会生成：

```text
maps/my_map.db    # RTAB-Map 数据库快照（/rtabmap/backup 服务）
maps/my_map.pgm   # 2D 占用栅格图
maps/my_map.yaml  # 栅格图元数据（map_saver_cli 用 /map 话题生成）
```

不指定名称时默认用时间戳：`bash scripts/save_map.sh`。

### 10.3 地图模式与选项

```bash
# 删除旧数据库，从零开始建新图（旧地图会覆盖，重要地图先 save_map.sh）
bash scripts/run_slam.sh /dev/ttyUSB0 115200 astra_pro true

# 使用已有数据库只做定位，不再向地图添加节点
LOCALIZATION=true bash scripts/run_slam.sh /dev/ttyUSB0 115200 astra_pro

# Agent 已在别处启动（run_agent.sh）时，SLAM 不重复启动 Agent
START_AGENT=false bash scripts/run_slam.sh /dev/ttyUSB0 115200 astra_pro
```

- `new_map=true`（第 4 个参数）对应 RTAB-Map 的 `--delete_db_on_start`，会删除
  `maps/rtabmap.db` 后重新建图。
- `LOCALIZATION=true` 对应 RTAB-Map 的 localization 模式（`Mem/IncrementalMemory=false`），
  用于加载已有数据库重定位，不能与 `new_map=true` 同时使用。
- 默认数据库路径为 `maps/rtabmap.db`（实际路径由脚本传入
  `database_path:="$ROOT/maps/rtabmap.db"`）。

### 10.4 修改相机安装位置和建图参数

直接使用 `ros2 launch` 可以传入更多参数：

```bash
ros2 launch diancar_host slam.launch.py \
  device:=/dev/ttyUSB0 baud:=115200 camera_model:=astra_pro \
  camera_x:=0.15 camera_y:=0.0 camera_z:=0.10 \
  camera_roll:=0.0 camera_pitch:=0.10 camera_yaw:=0.0 \
  database_path:="$HOME/lubancat4_host/maps/rtabmap.db"
```

- `camera_x/y/z` 单位是米，表示 `base_link` 到 `camera_link` 的平移；
  `camera_roll/pitch/yaw` 单位是弧度。默认全为 0，建议按实际安装位置和相机俯仰角测量设置，
  否则 TF 和后续导航用的底盘位姿会有偏差。
- 默认 `rtabmap_args` 为
  `--Rtabmap/DetectionRate 2 --Reg/Force3DoF true --Grid/FromDepth true`：
  每 2 秒处理一帧关键帧、约束平面 3 自由度运动、从深度生成栅格。
  RK3588 负载高时可把 `DetectionRate` 降为 1：
  ```bash
  ros2 launch diancar_host slam.launch.py camera_model:=astra_pro \
    rtabmap_args:="--Rtabmap/DetectionRate 1 --Reg/Force3DoF true --Grid/FromDepth true"
  ```
- 相机默认 30 fps，并设置 `depth_registration:=true`（深度图坐标对齐到彩色光心，
  frame 变为 `camera_color_optical_frame`）、`enable_point_cloud:=false`
  （不额外发布点云，降低 USB/CPU 负载）。
- 板卡接显示器时，可加 `rtabmap_viz:=true` 或 `rviz:=true` 查看实时地图
  （无显示器时保持默认的 false）。

### 10.5 验收建图结果

启动 `run_slam.sh` 后等待几秒，在另一个终端执行（先 `source install/setup.bash`）：

```bash
ros2 node list
# 应看到 /rtabmap/rgbd_odometry、/rtabmap/rtabmap、/camera/astra_camera_node、
# /base_to_camera_tf 等

ros2 topic list | grep -E '^/(map|rtabmap/|camera/)'
ros2 topic hz /camera/color/image_raw
ros2 topic hz /camera/depth/image_raw
ros2 topic echo /camera/color/camera_info --once

# TF 链路是否连通
ros2 run tf2_ros tf2_echo base_link camera_color_optical_frame
ros2 run tf2_ros tf2_echo map base_link

# 地图话题有数据
ros2 topic echo /map --once
ros2 service list | grep rtabmap
```

验收标准：

- 彩色和深度话题都有约 30 Hz 输出（`ros2 topic hz`）。
- `tf2_echo base_link camera_color_optical_frame` 能看到固定变换；
  小车移动后 `tf2_echo map base_link` 的平移/旋转会更新。
- RTAB-Map 的 `/map` 正常发布，且日志没有反复报 `Did not receive data`、
  `Failed to get transform` 或数据库打开失败。
- 小车缓慢走一圈后，`save_map.sh` 能生成有效的 `.pgm/.yaml` 且能看到大致房间轮廓；
  如果地图重影/丢失定位，先检查光照、纹理是否足够，以及相机俯仰角和 `camera_pitch` 是否一致。

### 10.6 建图操作建议与常见问题

- 先用 `run_slam.sh`、`run_teleop.sh` 架空车轮确认控制正常，再落地低速行驶。
- 行走时保持平稳、慢速，避免纯旋转或对着白墙/反光地面久留；
  相机要有足够纹理，避免强光直射和镜头遮挡。
- 当前视觉里程计只使用 Astra Pro 图像，尚未融合 STM32 编码器/Yaw 或 IMU；
  长时间行走可能存在累积漂移，走完后及时 `save_map.sh`。
- **建图没有 `/map`**：确认 `install_deps.sh` 已执行、`run_camera.sh astra_pro` 能看到
  `/camera/color/image_raw` 和 `/camera/depth/image_raw`；确认只有一份 Agent/相机在运行；
  查看终端 1 中 rtabmap 日志是否有同步/深度格式错误。
- **TF 缺少变换**：确认 `base_link -> camera_link` 由 `/base_to_camera_tf` 发布，
  且相机驱动有 `publish_tf=true`（`astra_pro.launch.xml` 默认已开启）；
  用 `ros2 run tf2_ros tf2_echo base_link camera_link` 检查。
- **`save_map.sh` 无法备份数据库**：必须在 RTAB-Map 运行期间执行，
  且服务名称为 `/rtabmap/backup`；若只想保存 DB，可以在正常停止 SLAM 后直接复制
  `maps/rtabmap.db`（首次使用 `rtabmap.db.back` 快照前请确认文件存在）。
- **建图很卡/掉帧**：确认没有同时开 RViz/rtabmap_viz，把
  `rtabmap_args` 的 `--Rtabmap/DetectionRate` 降为 1，并确认 Astra Pro 接在 USB 3.0 口。
- **数据库是空的或占满磁盘**：`maps/rtabmap.db` 会随建图增长，定期保存并清理不需要的
  旧数据库；切换地图前用 `new_map=true` 或替换 `database_path`。

## 11. 故障排查

### 11.1 相机驱动编译失败

- 确认 `astra_camera_msgs` 和 `micro_ros_msgs` 已先编译成功。
- 确认 `pkg-config --exists libuvc && echo OK` 输出 `OK`。
- 确认当前是 `aarch64` 的板子，并且
  `src/ros2_astra_camera/astra_camera/openni2_redist/arm64/libOpenNI2.so` 存在。
- 不要把 `astra_ws_src_230302`（ROS 1 / catkin）或 `OpenNI-Linux-x64-2.3.0.66`
  （x86_64）拷进 ROS 2 工作空间。
- 上游 `CMakeLists.txt` 把 `CMAKE_BUILD_TYPE` 写成 `Debug` 属于上游行为，不影响功能。

### 11.2 micro_ros_agent 编译失败

- 首次编译需要拉取 `https://github.com/eProsima/Micro-XRCE-DDS-Agent.git` 的
  `v2.4.2`，网络不通时失败。配置代理后重试：
  ```bash
  export http_proxy=http://<代理IP>:<端口>
  export https_proxy=http://<代理IP>:<端口>
  bash scripts/build_workspace.sh
  ```
- 确认已执行 `bash scripts/install_deps.sh`。

### 11.3 相机无法识别

```bash
lsusb | grep -i 2bc5
dmesg | tail -n 40
ls -l /dev/astra*
```

- 换到 USB 3.0 口和更好的线。
- 重新插拔，或执行：
  ```bash
  sudo udevadm control --reload-rules
  sudo udevadm trigger
  ```
- 上次异常退出可能留下 `/dev/shm` 信号量文件，可尝试：
  ```bash
  ros2 run astra_camera clean_shm_node
  ```

### 11.4 相机 launch 文件找不到

型号 `Astra Pro` 使用 `astra_pro.launch.xml`，不是 `astra_pro_plus.launch.xml`。
`scripts/run_camera.sh astra_pro` 会自动映射。

### 11.5 Agent 连不上 STM32

- 检查 `ls -l /dev/ttyUSB*`，确认设备名不是 `/dev/ttyUSB1` 等。
- 检查当前用户组：
  ```bash
  id
  groups
  ```
  确认包含 `dialout`，否则重新登录或 `newgrp dialout`。
- 检查 USB-TTL 的 TX/RX 是否交叉连接、GND 是否共地、STM32 `BOOT0` 是否为低。
- 检查波特率 115200 与 STM32 固件一致。
- 检查 STM32 固件是否已经启动并调用了微 ROS 初始化。

### 11.6 能在板子看到话题，但键盘控制无效

- 确认 `run_agent.sh` 终端没有报错，并且日志出现 session established。
- 确认 ROS 节点与 Agent 在同一个 `ROS_DOMAIN_ID`（默认都是 0）。
- 确认话题名字是 `/microROS_cmd` 和 `/microROS_steer`（区分大小写）。
- 确认话题类型是 `std_msgs/msg/Int32`：
  ```bash
  ros2 topic info /microROS_cmd -v
  ```

### 11.7 远程电脑也想看相机

在板子和远程电脑（例如 Windows WSL2 里的 Ubuntu 22.04 + ROS 2 Humble）上设置
同一个 `ROS_DOMAIN_ID`，并保证可以互通 DDS 组播或配置 FastDDS/CycloneDDS。
只在本机运行时不要设置 `ROS_LOCALHOST_ONLY=1`（否则远程看不到）。

## 12. 后续扩展

在基础链路验收通过后，再做视觉控制：

1. 新建节点订阅 `/camera/depth/image_raw` 或
   `/camera/depth/color/points`。
2. 根据前方障碍物深度，生成速度命令发布到 `/microROS_cmd`。
3. 根据目标横向偏差生成转向角发布到 `/microROS_steer`。
4. 加上超时停车保护：上位机超过一定时间没有收到新命令或节点退出时，
   发送停车命令（或由下位机固件增加通信超时保护）。
5. 已有 `/map`、`/rtabmap/cloud_map` 和 TF `map -> odom -> base_link` 后，
   下一步可接入 Nav2 做路径规划与自主导航。
