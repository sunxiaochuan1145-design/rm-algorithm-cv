#!/usr/bin/env bash
# 不接相机，用一张离线图模拟相机发布，验证检测节点。
# 用法: bash scripts/demo.sh <图片路径> [工作区路径，默认 ~/armor_ws]
set -e
IMG="${1:?用法: bash scripts/demo.sh <图片路径> [工作区]}"
WS="${2:-$HOME/armor_ws}"

source /opt/ros/humble/setup.bash
source "$WS/install/setup.bash"

ros2 run armor_detector detector_node > /tmp/armor_node.log 2>&1 &
NODE=$!
sleep 2

python3 "$WS/install/armor_detector/share/armor_detector/test/pub_image.py" "$IMG" \
  > /tmp/armor_pub.log 2>&1 &
PUB=$!
sleep 1

timeout 10 ros2 topic echo /armor_array --once || true

kill $PUB $NODE 2>/dev/null || true
wait 2>/dev/null || true
echo "--- node log ---"
tail -3 /tmp/armor_node.log
