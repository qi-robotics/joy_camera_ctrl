#!/usr/bin/env bash
# 在 110.57 上运行：从云台相机拉 RTSP，推送到远端 ZLM（本机）
set -euo pipefail

ZLM_HOST="${ZLM_HOST:?请设置 ZLM_HOST，例如 export ZLM_HOST=192.168.x.x}"
RTMP_BASE="rtmp://${ZLM_HOST}:1935/live"

run_stream() {
  local name="$1" rtsp_url="$2"
  while true; do
    echo "[$(date)] 开始转推: $name -> ${RTMP_BASE}/${name}"
    ffmpeg -hide_banner -loglevel warning \
      -rtsp_transport tcp -i "$rtsp_url" \
      -vf "scale=640:360" -c:v libx264 -preset ultrafast -tune zerolatency -pix_fmt yuv420p \
      -b:v 1000k -maxrate 1000k -bufsize 2000k \
      -an -f flv "${RTMP_BASE}/${name}" || true
    echo "[$(date)] $name 断开，2 秒后重连..."
    sleep 2
  done
}

case "${1:-}" in
  visible)
    run_stream visible "rtsp://192.168.144.108:554/stream=1"
    ;;
  infrared)
    run_stream infrared "rtsp://192.168.144.108:555/stream=2"
    ;;
  *)
    echo "用法: ZLM_HOST=<本机IP> $0 {visible|infrared}"
    echo "示例:"
    echo "  ZLM_HOST=192.168.1.100 $0 visible"
    echo "  ZLM_HOST=192.168.1.100 $0 infrared"
    exit 1
    ;;
esac
