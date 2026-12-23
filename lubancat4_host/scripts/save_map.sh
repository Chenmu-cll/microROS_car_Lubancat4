#!/usr/bin/env bash
# 保存当前 RTAB-Map 地图：
#   1) 调 /rtabmap/backup 生成数据库快照 maps/<name>.db
#   2) 用 nav2_map_server map_saver_cli 保存 2D 栅格 maps/<name>.pgm/.yaml
#
# 用法: bash scripts/save_map.sh [map_name] [map_topic] [database_path]
#   map_name 默认 map_YYYYmmdd_HHMMSS
# 运行前 RTAB-Map 必须在运行中，且 SLAM 已发布 /map。
set -eo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
source /opt/ros/humble/setup.bash
if [[ -f "$ROOT/install/setup.bash" ]]; then
  source "$ROOT/install/setup.bash"
fi

NAME="${1:-map_$(date +%Y%m%d_%H%M%S)}"
TOPIC="${2:-/map}"
DB="${3:-$ROOT/maps/rtabmap.db}"
DB="${DB/#\~/$HOME}"
MAPS_DIR="$ROOT/maps"
mkdir -p "$MAPS_DIR"
OUT="$MAPS_DIR/$NAME"

echo "== 1/2 备份 RTAB-Map 数据库 =="
if timeout 8 ros2 service call /rtabmap/backup std_srvs/srv/Empty "{}" >/dev/null 2>&1; then
  if [[ -f "${DB}.back" ]]; then
    cp -f "${DB}.back" "$MAPS_DIR/${NAME}.db"
    echo "数据库快照: $MAPS_DIR/${NAME}.db"
  else
    echo "警告: /rtabmap/backup 成功但未找到 ${DB}.back，跳过数据库快照"
  fi
else
  echo "警告: 无法调用 /rtabmap/backup（RTAB-Map 是否在运行？），跳过数据库快照"
fi

echo "== 2/2 保存 2D 栅格 =="
if timeout 20 ros2 run nav2_map_server map_saver_cli -f "$OUT" -t "$TOPIC"; then
  echo "2D 栅格: ${OUT}.pgm / ${OUT}.yaml"
else
  echo "保存 2D 栅格失败（检查 RTAB-Map 是否发布 $TOPIC，可 ros2 topic list | grep map）" >&2
  exit 1
fi
