#!/bin/bash
# 编译 joy_camera_ctrl
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "$0")" && pwd)"
BUILD_DIR="$SCRIPT_DIR/build"

echo "=== 编译 joy_camera_ctrl ==="

# 优先使用本项目自带的 CycloneDDS 库，避免与 ROS2 Humble 自带的旧版
# libcycloneddsidl.so / libddsc.so 冲突，导致 idlc 编译 IDL 失败
export LD_LIBRARY_PATH="$HOME/Programs/cyclonedds/lib:$HOME/Programs/cyclonedds-cxx/lib:${LD_LIBRARY_PATH:-}"

mkdir -p "$BUILD_DIR"
cd "$BUILD_DIR"
cmake ..
make -j$(nproc)

echo ""
echo "编译完成！执行: ./build/joy_camera_ctrl --config config.yaml"
