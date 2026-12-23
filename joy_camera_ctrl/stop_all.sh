#!/bin/bash
# 一键停止手柄控制云台相机

SCRIPT_DIR="$(cd "$(dirname "$0")" && pwd)"
PID_DIR="$SCRIPT_DIR/.pids"

stopped=0

# 通用停止函数：先按PID文件停，再用进程名杀所有残留
stop_by_name() {
    local name="$1"
    local pid_file="$2"
    local patterns="$3"  # 空格分隔的多个匹配模式

    # 1. 按 PID 文件停
    if [ -f "$pid_file" ]; then
        PID=$(cat "$pid_file")
        if kill -0 "$PID" 2>/dev/null; then
            kill "$PID" 2>/dev/null
            echo "[停止] $name PID=$PID"
            for i in $(seq 1 10); do
                kill -0 "$PID" 2>/dev/null || break
                sleep 0.2
            done
            if kill -0 "$PID" 2>/dev/null; then
                kill -9 "$PID" 2>/dev/null
                echo "[强制] $name 已强制终止"
            fi
        else
            echo "[跳过] $name PID=$PID 已不在运行"
        fi
        rm -f "$pid_file"
        stopped=$((stopped + 1))  
    fi

    # 2. 用进程名杀所有残留进程
    for pat in $patterns; do
        PIDS=$(pgrep -f "$pat" 2>/dev/null || true)
        if [ -n "$PIDS" ]; then
            echo "[清理] 发现 $name 残留进程: $PIDS"
            kill $PIDS 2>/dev/null
            sleep 0.5
            # 检查是否还在，强制杀
            PIDS_ALIVE=$(pgrep -f "$pat" 2>/dev/null || true)
            if [ -n "$PIDS_ALIVE" ]; then
                kill -9 $PIDS_ALIVE 2>/dev/null
                echo "[强制] $name 残留进程已强制终止"
            fi
            stopped=$((stopped + 1))
        fi
    done
}

# 停止云台控制器
stop_by_name "云台控制器" "$PID_DIR/camera_ctrl.pid" "joy_camera_ctrl"

if [ $stopped -eq 0 ]; then
    echo "[提示] 没有运行中的进程"
else
    echo "[完成] 所有进程已停止"
fi
