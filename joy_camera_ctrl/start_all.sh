#!/bin/bash
# 启动云台控制器（接收远端 DDS 手柄消息）
# 本机不启动手柄发布器，由另一台电脑 B 发布 Joy 消息

SCRIPT_DIR="$(cd "$(dirname "$0")" && pwd)"
PID_DIR="$SCRIPT_DIR/.pids"
CONFIG_FILE="$SCRIPT_DIR/config.yaml"

mkdir -p "$PID_DIR"

# 检查是否已在运行
if [ -f "$PID_DIR/camera_ctrl.pid" ]; then
    echo "[警告] 检测到已有进程运行，请先执行 ./stop_all.sh"
    exit 1
fi

# 检查配置文件
if [ ! -f "$CONFIG_FILE" ]; then
    echo "[错误] 配置文件不存在: $CONFIG_FILE"
    exit 1
fi
echo "[配置] 使用配置文件: $CONFIG_FILE"

# 启动云台控制器
CAMERA_CTRL_BIN="$SCRIPT_DIR/build/joy_camera_ctrl"
if [ ! -f "$CAMERA_CTRL_BIN" ]; then
    echo "[错误] 找不到控制器程序: $CAMERA_CTRL_BIN"
    echo "       请先执行: cd build && cmake .. && make"
    exit 1
fi

export LD_LIBRARY_PATH="$SCRIPT_DIR/lib${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}"

echo "[启动] 云台控制器 (接收远端手柄消息) ..."
cd "$SCRIPT_DIR"
"$CAMERA_CTRL_BIN" --config "$CONFIG_FILE" &
echo $! > "$PID_DIR/camera_ctrl.pid"

sleep 1

if ! kill -0 "$(cat "$PID_DIR/camera_ctrl.pid")" 2>/dev/null; then
    echo "[错误] 云台控制器启动失败"
    rm -f "$PID_DIR/camera_ctrl.pid"
    exit 1
fi
echo "[成功] 云台控制器 PID=$(cat "$PID_DIR/camera_ctrl.pid")"

echo ""
echo "========================================="
echo "  云台控制器已启动 (接收远端手柄消息)"
echo "  配置文件: $CONFIG_FILE"
echo "  D-Pad ↑↓: 俯仰    D-Pad ←→: 航向"
echo "  A: 拍照    B: 回中    Ctrl+C: 停止"
echo "========================================="
echo "  停止: ./stop_all.sh"
echo "========================================="
