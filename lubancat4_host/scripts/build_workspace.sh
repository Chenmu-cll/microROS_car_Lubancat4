#!/usr/bin/env bash
# 编译相机驱动、micro-ROS Agent 和上位机控制包。
set -eo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
cd "$ROOT"

if [[ ! -f /opt/ros/humble/setup.bash ]]; then
  echo "没有找到 /opt/ros/humble/setup.bash，请先安装 ROS 2 Humble。"
  exit 1
fi

source /opt/ros/humble/setup.bash
JOBS="${JOBS:-2}"
export MAKEFLAGS="-j${JOBS}"

echo "== 1/3 编译消息包和上位机控制包 =="
colcon build --base-paths src \
  --packages-select astra_camera_msgs micro_ros_msgs diancar_host \
  --parallel-workers "$JOBS" \
  --cmake-args -DCMAKE_BUILD_TYPE=Release
source install/setup.bash

echo "== 2/3 编译 Astra 相机驱动（arm64） =="
colcon build --base-paths src \
  --packages-select astra_camera \
  --parallel-workers "$JOBS" \
  --cmake-args -DCMAKE_BUILD_TYPE=Release
source install/setup.bash

echo "== 3/3 编译 micro-ROS Agent（首次会从 GitHub 下载 Micro-XRCE-DDS-Agent v2.4.2，需要网络或代理） =="
colcon build --base-paths src \
  --packages-select micro_ros_agent \
  --parallel-workers "$JOBS" \
  --cmake-args -DCMAKE_BUILD_TYPE=Release

cat <<EOF

编译完成。
请执行:
  echo 'source ${ROOT}/install/setup.bash' >> ~/.bashrc
  source ~/.bashrc
然后执行: bash scripts/install_permissions.sh
EOF
