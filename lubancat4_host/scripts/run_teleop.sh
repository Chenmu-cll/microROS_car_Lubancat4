#!/usr/bin/env bash
# 键盘控制小车（w/s 调速，a/d 转向，空格停车，q 退出）
set -eo pipefail
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
source /opt/ros/humble/setup.bash
source "$ROOT/install/setup.bash"
exec ros2 run diancar_host teleop_ackermann
