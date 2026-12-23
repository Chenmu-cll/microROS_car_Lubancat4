#!/usr/bin/env bash
# 运行 Orbbec Astra 相机：bash scripts/run_camera.sh [astra|astra_pro|astra_pro_plus]
set -eo pipefail
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
source /opt/ros/humble/setup.bash
source "$ROOT/install/setup.bash"
MODEL="${1:-astra_pro}"
CAMERA_NAME="${2:-camera}"
case "$MODEL" in
  astra_pro_plus|astro_pro_plus) LAUNCH_FILE="astro_pro_plus.launch.xml" ;;
  astra_pro) LAUNCH_FILE="astra_pro.launch.xml" ;;
  astra) LAUNCH_FILE="astra.launch.xml" ;;
  *) LAUNCH_FILE="$MODEL" ;;
esac
if [[ "$LAUNCH_FILE" != *.launch.xml ]]; then
  LAUNCH_FILE="${LAUNCH_FILE}.launch.xml"
fi
exec ros2 launch astra_camera "$LAUNCH_FILE" camera_name:="$CAMERA_NAME"
