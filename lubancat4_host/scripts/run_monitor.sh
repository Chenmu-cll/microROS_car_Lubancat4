#!/usr/bin/env bash
# 显示 STM32 发布的 Yaw 和左右编码器计数
set -eo pipefail
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
source /opt/ros/humble/setup.bash
source "$ROOT/install/setup.bash"
exec ros2 run diancar_host status_monitor
