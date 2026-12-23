#!/usr/bin/env bash
# =============================================================================
# 卸载脚本 —— 把 deploy.sh + install_sys_libs.sh 做过的改动回滚到干净状态
#
# 回滚范围：
#   A. deploy.sh 部署的文件
#         $HOME/Programs/{cyclonedds, cyclonedds-cxx}
#         $HOME/workspace/joy_camera_ctrl
#         $HOME/.config/systemd/user/joy-camera-ctrl.service
#   B. install_sys_libs.sh 装的 apt 开发包
#         cmake g++ make libyaml-cpp-dev ffmpeg
#         qtbase5-dev qtbase5-dev-tools libqt5widgets5 libqt5network5
#         libxcb-xinerama0 libgl1
#   C. deploy.sh 在迁移包内生成的 build/ 编译产物
#
# 用法：
#   bash uninstall.sh --dry-run     # 预览（默认）
#   bash uninstall.sh               # 交互确认后执行
#   bash uninstall.sh --yes         # 跳过确认直接执行
# =============================================================================
set -uo pipefail

PKG_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
NEW_HOME="$HOME"
PROGRAMS_DIR="$NEW_HOME/Programs"
WORKSPACE_DIR="$NEW_HOME/workspace"
SYSTEMD_USER_DIR="$NEW_HOME/.config/systemd/user"

DRY_RUN=1
ASK_CONFIRM=1
[[ "${1:-}" == "--dry-run" ]] && DRY_RUN=1
[[ "${1:-}" == "--yes" ]] && { DRY_RUN=0; ASK_CONFIRM=0; }

run() {
    if [[ $DRY_RUN -eq 1 ]]; then
        echo "  [dry-run] $*"
    else
        eval "$@"
    fi
}

echo "============================================"
echo "  卸载：回滚部署 + 系统依赖 + 自启服务"
echo "============================================"
echo "  迁移包目录 : $PKG_DIR"
echo "  目标家目录 : $NEW_HOME"
[[ $DRY_RUN -eq 1 ]] && echo "  模式       : DRY-RUN（不会改动任何东西）"
echo ""

# -----------------------------------------------------------------------------
# A. 停止并禁用自启服务
# -----------------------------------------------------------------------------
echo "==> [A] 停止并禁用自启服务"
if systemctl --user is-active joy-camera-ctrl &>/dev/null; then
    echo "  停止服务: joy-camera-ctrl"
    run "systemctl --user stop joy-camera-ctrl"
fi
if systemctl --user is-enabled joy-camera-ctrl &>/dev/null; then
    echo "  禁用自启: joy-camera-ctrl"
    run "systemctl --user disable joy-camera-ctrl"
fi
echo ""

# -----------------------------------------------------------------------------
# B. 删除 deploy.sh 部署的目录 + 服务文件
# -----------------------------------------------------------------------------
echo "==> [B] 删除部署目录"
declare -a DEPLOY_DIRS=(
    "$PROGRAMS_DIR/cyclonedds"
    "$PROGRAMS_DIR/cyclonedds-cxx"
    "$WORKSPACE_DIR/joy_camera_ctrl"
)
for d in "${DEPLOY_DIRS[@]}"; do
    if [[ -e "$d" || -L "$d" ]]; then
        echo "  x $d"
        run "rm -rf '$d'"
    else
        echo "  - 不存在，跳过: $d"
    fi
done

# 删除服务文件
SERVICE_FILE="$SYSTEMD_USER_DIR/joy-camera-ctrl.service"
if [[ -f "$SERVICE_FILE" ]]; then
    echo "  x $SERVICE_FILE"
    run "rm -f '$SERVICE_FILE'"
    run "systemctl --user daemon-reload"
else
    echo "  - 不存在，跳过: $SERVICE_FILE"
fi

# Programs / workspace 空目录也顺手清理（仅当为空）
for d in "$PROGRAMS_DIR" "$WORKSPACE_DIR"; do
    if [[ -d "$d" ]]; then
        if [[ -z "$(ls -A "$d" 2>/dev/null)" ]]; then
            echo "  x 空目录 $d"
            run "rmdir '$d'"
        else
            echo "  - 非空，保留: $d (内含其它内容)"
        fi
    fi
done
echo ""

# -----------------------------------------------------------------------------
# B'. 删除 deploy.sh 在迁移包内生成的第三方库编译产物 build/
# -----------------------------------------------------------------------------
echo "==> [B'] 删除迁移包内编译产物 build/"
BUILD_DIR="$PKG_DIR/build"
if [[ -e "$BUILD_DIR" || -L "$BUILD_DIR" ]]; then
    echo "  x $BUILD_DIR"
    run "rm -rf '$BUILD_DIR'"
else
    echo "  - 不存在，跳过: $BUILD_DIR"
fi
echo ""

# -----------------------------------------------------------------------------
# C. 卸载 apt 开发包
# -----------------------------------------------------------------------------
echo "==> [C] 卸载 apt 开发包"
APT_PKGS="cmake g++ make libyaml-cpp-dev ffmpeg \
qtbase5-dev qtbase5-dev-tools libqt5widgets5 libqt5network5 \
libxcb-xinerama0 libgl1"
echo "  将 purge: $APT_PKGS"
if [[ $DRY_RUN -eq 1 ]]; then
    echo "  [dry-run] sudo apt-get purge -y $APT_PKGS"
else
    sudo apt-get purge -y $APT_PKGS
fi
echo ""

# -----------------------------------------------------------------------------
# 确认环节
# -----------------------------------------------------------------------------
if [[ $DRY_RUN -eq 1 ]]; then
    echo "============================================"
    echo "  ✅ DRY-RUN 完成，未做任何改动"
    echo "  正式执行: bash uninstall.sh --yes"
    echo "============================================"
    exit 0
fi

if [[ $ASK_CONFIRM -eq 1 ]]; then
    echo "⚠️  即将真正删除上述目录并卸载软件包，此操作不可恢复！"
    read -r -p "确认继续? [y/N] " ans
    case "$ans" in
        y|Y|yes|YES) echo "  继续..." ;;
        *) echo "  已取消。"; exit 0 ;;
    esac
fi

echo "============================================"
echo "  ✅ 卸载完成，环境已回到干净状态"
echo "============================================"
echo ""
echo "重装测试流程："
echo "  1. sudo bash install_sys_libs.sh        # 先装 apt 库(cmake/g++/ffmpeg/Qt5...)"
echo "  2. bash deploy.sh                       # 再归位依赖 + 服务"
echo "  3. cd ~/workspace/joy_camera_ctrl && bash build.sh"
echo "  4. systemctl --user enable --now joy-camera-ctrl  # 启用自启服务"
