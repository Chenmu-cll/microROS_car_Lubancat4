#!/usr/bin/env bash
# 在 LubanCat4（Ubuntu 22.04 arm64）上安装 ROS 2 Humble。
set -eo pipefail

if [[ -r /etc/os-release ]]; then
  . /etc/os-release
  if [[ "${VERSION_CODENAME:-}" != "jammy" ]]; then
    echo "警告：当前系统不是 Ubuntu 22.04 (jammy)，检测到: ${PRETTY_NAME:-unknown}"
    echo "本脚本按 LubanCat4 的 Ubuntu 22.04 arm64 镜像编写，请确认后再继续。"
    read -r -p "输入 YES 继续: " ok
    [[ "$ok" == "YES" ]] || exit 1
  fi
fi

echo "架构: $(uname -m)  系统: $(. /etc/os-release && echo "${PRETTY_NAME:-unknown}")"
if [[ "$(uname -m)" != "aarch64" && "$(uname -m)" != "arm64" ]]; then
  echo "警告：当前不是 aarch64/arm64，仍将按当前架构安装。"
fi

ROS_APT_MIRROR="${ROS_APT_MIRROR:-https://mirrors.tuna.tsinghua.edu.cn/ros2/ubuntu}"
ROS_KEY_URL="${ROS_KEY_URL:-https://mirrors.tuna.tsinghua.edu.cn/rosdistro/ros.key}"

sudo apt-get update
sudo apt-get install -y curl gnupg lsb-release software-properties-common ca-certificates
sudo add-apt-repository -y universe || true

sudo install -d -m 0755 /usr/share/keyrings
curl -fsSL "$ROS_KEY_URL" | sudo gpg --dearmor --yes -o /usr/share/keyrings/ros-archive-keyring.gpg

ARCH="$(dpkg --print-architecture)"
CODENAME="$(. /etc/os-release && echo "${UBUNTU_CODENAME:-jammy}")"
echo "deb [arch=${ARCH} signed-by=/usr/share/keyrings/ros-archive-keyring.gpg] ${ROS_APT_MIRROR} ${CODENAME} main" \
  | sudo tee /etc/apt/sources.list.d/ros2.list >/dev/null

sudo apt-get update
sudo apt-get install -y --no-install-recommends \
  ros-humble-ros-base \
  ros-humble-rmw-fastrtps-cpp \
  ros-humble-rmw-cyclonedds-cpp \
  ros-humble-rqt-image-view \
  ros-humble-image-transport \
  ros-humble-image-publisher \
  ros-humble-cv-bridge \
  python3-colcon-common-extensions \
  ros-dev-tools

if ! grep -qE '^[[:space:]]*source[[:space:]]+/opt/ros/humble/setup\.bash' "$HOME/.bashrc" 2>/dev/null; then
  echo 'source /opt/ros/humble/setup.bash' >> "$HOME/.bashrc"
fi

echo "ROS 2 Humble 安装完成。新开终端或执行: source /opt/ros/humble/setup.bash"
echo "下一步: bash scripts/install_deps.sh"
