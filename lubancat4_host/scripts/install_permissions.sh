#!/usr/bin/env bash
# 安装 Orbbec USB 规则，并把当前用户加入串口/视频组。
set -eo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
RULES="$ROOT/src/ros2_astra_camera/astra_camera/scripts/56-orbbec-usb.rules"

if [[ ! -f "$RULES" ]]; then
  echo "找不到 udev 规则文件: $RULES"
  exit 1
fi

sudo install -m 0644 "$RULES" /etc/udev/rules.d/56-orbbec-usb.rules
sudo udevadm control --reload-rules
sudo udevadm trigger

TARGET_USER="${SUDO_USER:-${USER}}"
if [[ -n "$TARGET_USER" && "$TARGET_USER" != "root" ]]; then
  sudo usermod -aG dialout,video "$TARGET_USER" || true
  echo "已把 $TARGET_USER 加入 dialout、video 组（需要注销重新登录，或重新 SSH 登录后生效）。"
fi

echo "完成。重新插拔相机和 USB-TTL；用 'ls -l /dev/astra* /dev/ttyUSB*' 检查设备。"
