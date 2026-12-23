#!/usr/bin/env bash
# 安装 Astra 相机驱动、micro-ROS Agent 源码和 RTAB-Map SLAM 所需依赖。
set -eo pipefail

if [[ ! -f /opt/ros/humble/setup.bash ]]; then
  echo "没有找到 /opt/ros/humble/setup.bash，请先执行: bash scripts/install_ros2_humble.sh"
  exit 1
fi

source /opt/ros/humble/setup.bash
sudo apt-get update

sudo apt-get install -y \
  build-essential cmake git pkg-config usbutils \
  libgflags-dev libgoogle-glog-dev libusb-1.0-0-dev libeigen3-dev nlohmann-json3-dev \
  ros-humble-ament-index-cpp \
  ros-humble-ament-lint-auto \
  ros-humble-ament-lint-common \
  ros-humble-builtin-interfaces \
  ros-humble-camera-info-manager \
  ros-humble-class-loader \
  ros-humble-cv-bridge \
  ros-humble-fastcdr \
  ros-humble-fastrtps \
  ros-humble-image-geometry \
  ros-humble-image-publisher \
  ros-humble-image-transport \
  ros-humble-message-filters \
  ros-humble-nav2-map-server \
  ros-humble-rclcpp \
  ros-humble-rclcpp-components \
  ros-humble-rcutils \
  ros-humble-rmw-dds-common \
  ros-humble-rmw-fastrtps-cpp \
  ros-humble-rmw-fastrtps-shared-cpp \
  ros-humble-rosidl-default-generators \
  ros-humble-rosidl-default-runtime \
  ros-humble-rtabmap-launch \
  ros-humble-rtabmap-sync \
  ros-humble-sensor-msgs \
  ros-humble-std-msgs \
  ros-humble-std-srvs \
  ros-humble-tf2 \
  ros-humble-tf2-eigen \
  ros-humble-tf2-msgs \
  ros-humble-tf2-ros \
  ros-humble-tf2-sensor-msgs

# Astra Pro 的 RGB 走 UVC。优先使用发行版 libuvc；没有时从源码编译。
export PKG_CONFIG_PATH="/usr/local/lib/pkgconfig:/usr/local/share/pkgconfig:${PKG_CONFIG_PATH:-}"
if ! pkg-config --exists libuvc; then
  if apt-cache show libuvc-dev >/dev/null 2>&1; then
    sudo apt-get install -y libuvc-dev
  fi
fi

if ! pkg-config --exists libuvc; then
  echo "apt 中没有可用的 libuvc，开始从源码编译 libuvc..."
  TMPDIR_UVc="$(mktemp -d)"
  trap 'rm -rf "$TMPDIR_UVc"' EXIT
  git clone --depth 1 https://github.com/libuvc/libuvc.git "$TMPDIR_UVc/libuvc"
  cmake -S "$TMPDIR_UVc/libuvc" -B "$TMPDIR_UVc/libuvc/build" -DCMAKE_BUILD_TYPE=Release
  cmake --build "$TMPDIR_UVc/libuvc/build" -j"$(nproc)"
  sudo cmake --install "$TMPDIR_UVc/libuvc/build"
  sudo ldconfig
fi

echo "依赖安装完成。libuvc: $(pkg-config --modversion libuvc 2>/dev/null || echo unknown)"
echo "下一步: bash scripts/build_workspace.sh"
