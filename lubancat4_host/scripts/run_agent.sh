#!/usr/bin/env bash
# 启动 STM32 的 micro-ROS Serial Agent。
set -eo pipefail
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
source /opt/ros/humble/setup.bash
source "$ROOT/install/setup.bash"
DEV="${1:-/dev/ttyUSB0}"
BAUD="${2:-115200}"
exec ros2 run micro_ros_agent micro_ros_agent serial --dev "$DEV" -b "$BAUD"
