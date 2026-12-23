#!/usr/bin/env bash
# =============================================================================
# 部署脚本 —— 把迁移包内的依赖归位到目标机标准位置
#
# 归位目标（与 CMakeLists.txt 中的路径引用一致）：
#   2 个库  -> $HOME/Programs/
#               cyclonedds / cyclonedds-cxx
#   1 个项目 -> $HOME/workspace/
#               joy_camera_ctrl
#   1 个服务 -> $HOME/.config/systemd/user/
#               joy-camera-ctrl.service  (开机自启)
#
# 注意：路径/user 名由 CMakeLists($ENV{HOME}) 与脚本($HOME) 自适配，
#       服务文件使用 systemd 的 %h 转义符表示家目录，无需文本替换。
#
# 用法：
#   bash deploy.sh            # 正式执行
#   bash deploy.sh --dry-run  # 只打印将要做的操作，不改动
# =============================================================================
set -euo pipefail

PKG_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
NEW_HOME="$HOME"
PROGRAMS_DIR="$NEW_HOME/Programs"
WORKSPACE_DIR="$NEW_HOME/workspace"
SYSTEMD_USER_DIR="$NEW_HOME/.config/systemd/user"

DRY_RUN=0
[[ "${1:-}" == "--dry-run" ]] && DRY_RUN=1

run() { if [[ $DRY_RUN -eq 1 ]]; then echo "  [dry-run] $*"; else eval "$@"; fi }

echo "============================================"
echo "  部署：依赖归位 + 自启动服务"
echo "============================================"
echo "  迁移包目录 : $PKG_DIR"
echo "  目标家目录 : $NEW_HOME"
[[ $DRY_RUN -eq 1 ]] && echo "  模式       : DRY-RUN（不改动文件）"
echo ""

# -----------------------------------------------------------------------------
# 1. 2 个第三方库的源码 -> 编译到 build/ 再归位到 $HOME/Programs/
#    编译顺序必须先 cyclonedds，再 cyclonedds-cxx（后者依赖前者）
# -----------------------------------------------------------------------------
echo "==> [1/3] 编译第三方库源码 -> $PROGRAMS_DIR"
run "mkdir -p '$PROGRAMS_DIR'"
BUILD_DIR="$PKG_DIR/build"
run "mkdir -p '$BUILD_DIR'"

declare -A LIB_MAP=(
    [cyclonedds]=cyclonedds
    [cyclonedds-cxx]=cyclonedds-cxx
)
# 固定编译顺序：cyclonedds 必须在 cyclonedds-cxx 之前
LIB_ORDER=(cyclonedds cyclonedds-cxx)
for src in "${LIB_ORDER[@]}"; do
    dst="$PROGRAMS_DIR/${LIB_MAP[$src]}"
    src_dir="$PKG_DIR/$src"
    if [[ ! -d "$src_dir" ]]; then
        echo "  ❌ 迁移包缺少 $src 源码，请检查包结构"; exit 1
    fi
    if [[ -e "$dst" ]]; then
        echo "  ⚠️  已存在，跳过编译与拷贝: $dst"
        continue
    fi
    echo "  -> 编译 $src"
    lib_build="$BUILD_DIR/$src"
    run "mkdir -p '$lib_build'"
    run "cmake -S '$src_dir' -B '$lib_build' -DCMAKE_INSTALL_PREFIX='$dst' -DCMAKE_BUILD_TYPE=Release -DCMAKE_PREFIX_PATH='$PROGRAMS_DIR'"
    run "cmake --build '$lib_build' --parallel $(nproc 2>/dev/null || echo 4)"
    run "cmake --install '$lib_build'"
    echo "  -> 安装到 $dst"
done
echo ""

# -----------------------------------------------------------------------------
# 2. 1 个项目 -> $HOME/workspace/
# -----------------------------------------------------------------------------
echo "==> [2/3] 项目归位 -> $WORKSPACE_DIR"
run "mkdir -p '$WORKSPACE_DIR'"
declare -A PROJ_MAP=(
    [joy_camera_ctrl]=joy_camera_ctrl
)
for src in "${!PROJ_MAP[@]}"; do
    dst="$WORKSPACE_DIR/${PROJ_MAP[$src]}"
    if [[ ! -d "$PKG_DIR/$src" ]]; then
        echo "  ❌ 迁移包缺少 $src，请检查包结构"; exit 1
    fi
    if [[ -e "$dst" ]]; then
        echo "  ⚠️  已存在，跳过: $dst"
    else
        echo "  -> $dst"
        run "cp -a '$PKG_DIR/$src' '$dst'"
    fi
done
echo ""

# -----------------------------------------------------------------------------
# 3. systemd 用户服务 -> $HOME/.config/systemd/user/
#    服务文件使用 %h 转义符（systemd 中等于 $HOME），无需文本替换
# -----------------------------------------------------------------------------
echo "==> [3/3] 安装自启动服务 -> $SYSTEMD_USER_DIR"
SERVICE_FILE="$PKG_DIR/joy-camera-ctrl.service"
if [[ ! -f "$SERVICE_FILE" ]]; then
    echo "  ❌ 迁移包缺少 joy-camera-ctrl.service，请检查包结构"; exit 1
fi
run "mkdir -p '$SYSTEMD_USER_DIR'"
run "cp '$SERVICE_FILE' '$SYSTEMD_USER_DIR/joy-camera-ctrl.service'"
echo "  -> $SYSTEMD_USER_DIR/joy-camera-ctrl.service"
run "systemctl --user daemon-reload"
run "systemctl --user enable joy-camera-ctrl"
echo "  -> 已设置开机自启（systemctl --user enable joy-camera-ctrl）"
echo ""

echo "============================================"
echo "  ✅ 归位完成"
echo "============================================"
cat <<EOF

下一步（请按顺序执行）：
  1. 装系统库              bash $PKG_DIR/install_sys_libs.sh
     （apt 开发库：cmake g++ make libyaml-cpp-dev ffmpeg）
  2. 编译 C++ 程序         cd $WORKSPACE_DIR/joy_camera_ctrl && bash build.sh
  3. 修改配置              vim $WORKSPACE_DIR/joy_camera_ctrl/config.yaml
     （需要修改: camera.ip, dds.domain_id, gimbal.mount_mode 等）
  4. 检查运行状态          systemctl --user status joy-camera-ctrl
     （自启服务已由本脚本启用；如需立即启动：systemctl --user start joy-camera-ctrl）

说明：
  - 本脚本会先编译 cyclonedds 与 cyclonedds-cxx 源码（按依赖顺序）到 build/，
    再用 cmake --install 把安装产物归位到 \$HOME/Programs/，不做任何文本替换。
  - 目录布局（2 库在 Programs，1 项目在 workspace）与 CMakeLists.txt 的路径引用一致。
  - 服务文件使用 systemd 的 %h 转义符表示家目录，无需按用户名修改。
  - 路径/user 名由 CMakeLists(\$ENV{HOME}) 与脚本(\$HOME) 自适配。
  - 已存在的目录不会被覆盖；如需强制更新请先手动删除旧目录。
EOF
