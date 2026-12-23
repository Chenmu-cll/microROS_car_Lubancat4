#!/usr/bin/env bash
# 同时启动 micro-ROS Agent 和（可选）相机。
# 用法: bash scripts/run_bringup.sh [serial_dev] [baud] [camera_model|none]
set -eo pipefail
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
source /opt/ros/humble/setup.bash
source "$ROOT/install/setup.bash"
DEV="${1:-/dev/ttyUSB0}"
BAUD="${2:-115200}"
MODEL="${3:-none}"
exec ros2 launch diancar_host bringup.launch.py \
  device:="$DEV" baud:="$BAUD" camera_model:="$MODEL"
