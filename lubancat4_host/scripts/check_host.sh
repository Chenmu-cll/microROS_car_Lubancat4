#!/usr/bin/env bash
# LubanCat4 上位机环境自检
set -e
echo "===== 系统 ====="
uname -a
. /etc/os-release 2>/dev/null && echo "$PRETTY_NAME"
echo
echo "===== ROS 2 ====="
if [[ -f /opt/ros/humble/setup.bash ]]; then
  source /opt/ros/humble/setup.bash
  echo "ROS_DISTRO=$ROS_DISTRO"
  if command -v ros2 >/dev/null 2>&1; then
    echo "ros2: $(command -v ros2)"
  else
    echo "ros2 命令不可用"
  fi
else
  echo "缺少 /opt/ros/humble/setup.bash（ROS 2 Humble 未安装）"
fi
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
if [[ -f "$ROOT/install/setup.bash" ]]; then
  source "$ROOT/install/setup.bash"
  echo "工作空间: $ROOT/install"
  for p in astra_camera astra_camera_msgs micro_ros_agent micro_ros_msgs diancar_host; do
    if ros2 pkg prefix "$p" >/dev/null 2>&1; then
      echo "  包 $p: OK ($(ros2 pkg prefix "$p"))"
    else
      echo "  包 $p: 未找到"
    fi
  done
  for p in rtabmap_launch rtabmap_slam rtabmap_sync nav2_map_server; do
    if ros2 pkg prefix "$p" >/dev/null 2>&1; then
      echo "  SLAM 包 $p: OK ($(ros2 pkg prefix "$p"))"
    else
      echo "  SLAM 包 $p: 未找到（执行 bash scripts/install_deps.sh）"
    fi
  done
else
  echo "工作空间尚未编译: $ROOT/install/setup.bash 不存在"
fi
echo
echo "===== USB 设备 ====="
if command -v lsusb >/dev/null 2>&1; then
  lsusb | grep -i '2bc5' || echo "未发现 Orbbec 设备（VID 2bc5）"
else
  echo "没有 lsusb 命令（sudo apt install usbutils）"
fi
echo
echo "===== 串口/相机节点 ====="
ls -l /dev/ttyUSB* /dev/ttyACM* /dev/astra* 2>/dev/null || echo "没有 /dev/ttyUSB* /dev/ttyACM* /dev/astra*"
echo
echo "===== 用户组 ====="
id
echo
echo "===== 内存/存储 ====="
free -h 2>/dev/null || true
df -h "$ROOT" 2>/dev/null || true
