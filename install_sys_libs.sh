#!/usr/bin/env bash
# 安装 joy_camera_ctrl 所需的系统级第三方库
#   cmake / g++ / make    —— 构建工具
#   libyaml-cpp-dev       —— YAML 配置解析（CMake find_package 自动找到）
#   ffmpeg                —— RTSP 截帧拍照
#   qtbase5-dev           —— gimbal_test_ui（Qt5 云台测试界面）编译依赖 Qt5::Widgets/Network
#   Qt5 运行/插件库       —— 二进制拷贝到其它电脑运行所需
#
# CycloneDDS / CycloneDDS-CXX 已由 deploy.sh 从迁移包归位到 $HOME/Programs/，
# 不走 apt，版本固定为 0.10.5。
#
# 用法：
#   sudo bash install_sys_libs.sh
set -euo pipefail

echo "==> 更新 apt 索引"
sudo apt-get update

echo "==> 安装构建工具 + 运行依赖"
sudo apt-get install -y \
    cmake \
    g++ \
    make \
    libyaml-cpp-dev \
    ffmpeg \
    qtbase5-dev \
    qtbase5-dev-tools \
    libqt5widgets5 \
    libqt5network5 \
    libxcb-xinerama0 \
    libgl1

echo "==> 验证安装"
echo -n "cmake 版本: "; cmake --version | head -1
echo -n "g++ 版本:   "; g++ --version | head -1
echo -n "yaml-cpp:   "; ls /usr/include/yaml-cpp/yaml.h >/dev/null 2>&1 && echo "OK" || echo "缺失"
echo -n "ffmpeg:     "; ffmpeg -version 2>/dev/null | head -1 || echo "缺失"
echo -n "Qt5:        "; (qmake --version 2>/dev/null || ls /usr/lib/x86_64-linux-gnu/cmake/Qt5/Qt5Config.cmake >/dev/null 2>&1) && echo "OK" || echo "缺失"
echo -n "CycloneDDS: "; ls $HOME/Programs/cyclonedds/include/dds/ddsc/dds_public_impl.h >/dev/null 2>&1 && echo "OK ($HOME/Programs/cyclonedds)" || echo "缺失（请先运行 deploy.sh）"
echo -n "CycloneDDS-CXX: "; ls $HOME/Programs/cyclonedds-cxx/include/ddscxx/dds/subscriber.hpp >/dev/null 2>&1 && echo "OK ($HOME/Programs/cyclonedds-cxx)" || echo "缺失（请先运行 deploy.sh）"

echo ""
echo "==> 完成。CMake 会自动在 $HOME/Programs 和 /usr 下找到依赖。"
