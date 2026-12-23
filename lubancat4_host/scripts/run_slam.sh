#!/usr/bin/env bash
# 启动 micro-ROS Agent + Astra Pro + RTAB-Map 深度相机 SLAM。
#
# 用法: bash scripts/run_slam.sh [serial_dev] [baud] [camera_model] [new_map]
#   new_map=true  删除 maps/rtabmap.db 重新建图（会先提醒备份旧地图）
#
# 环境变量:
#   START_AGENT=false  不启动 Agent（默认 true）
#   LOCALIZATION=true  使用已有数据库只定位、不再建图（默认 false）
set -eo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
source /opt/ros/humble/setup.bash
source "$ROOT/install/setup.bash"

DEV="${1:-/dev/ttyUSB0}"
BAUD="${2:-115200}"
MODEL="${3:-astra_pro}"
NEW_MAP="${4:-false}"
START_AGENT="${START_AGENT:-true}"
LOCALIZATION="${LOCALIZATION:-false}"

if [[ "${NEW_MAP,,}" == "true" && "${LOCALIZATION,,}" == "true" ]]; then
  echo "new_map=true 与 LOCALIZATION=true 不能同时使用" >&2
  exit 1
fi

mkdir -p "$ROOT/maps"

exec ros2 launch diancar_host slam.launch.py \
  device:="$DEV" \
  baud:="$BAUD" \
  camera_model:="$MODEL" \
  start_agent:="$START_AGENT" \
  new_map:="$NEW_MAP" \
  localization:="$LOCALIZATION" \
  database_path:="$ROOT/maps/rtabmap.db"
