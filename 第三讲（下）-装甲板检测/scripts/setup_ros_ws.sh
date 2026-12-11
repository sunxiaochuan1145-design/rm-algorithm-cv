#!/usr/bin/env bash
# 把本目录 src/ 下的两个包复制到 ROS 2 工作区并编译。
# 用法: bash scripts/setup_ros_ws.sh [工作区路径，默认 ~/armor_ws]
set -e

HERE="$(cd "$(dirname "$0")" && pwd)"
SRC="$HERE/../src"
DST="${1:-$HOME/armor_ws}"

mkdir -p "$DST/src"
rm -rf "$DST/src/armor_interfaces" "$DST/src/armor_detector"
cp -r "$SRC/armor_interfaces" "$SRC/armor_detector" "$DST/src/"

cd "$DST"
source /opt/ros/humble/setup.bash
colcon build --packages-select armor_interfaces armor_detector

echo ""
echo "编译完成。每个新终端先执行："
echo "  source /opt/ros/humble/setup.bash"
echo "  source $DST/install/setup.bash"
