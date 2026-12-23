# joy_camera_ctrl 项目结构图

## 项目概述
手柄控制云台相机系统，通过DDS订阅手柄消息，UDP控制云卓云台相机，提供HTTP API接口。

## 目录结构

```
joy_camera_ctrl/
├── CMakeLists.txt              # 主项目CMake配置
├── config.yaml                 # 配置文件（相机、DDS、云台、HTTP参数）
├── cyclonedds.xml              # CycloneDDS网络配置
├── API_DOC.md                  # 温度表图片回传服务SDK文档
├── README.md                   # 项目说明
│
├── src/                        # 源代码目录
│   └── main.cpp                # 主程序入口，加载配置并启动控制器
│
├── include/                    # 头文件目录
│   ├── joy_camera_controller.h # 核心控制器类（DDS订阅、HTTP服务、云台控制）
│   ├── yunzhuo_protocol.h      # 云卓云台协议实现（帧构建、命令生成）
│   ├── camera_udp_client.h     # UDP通信客户端（与相机交互）
│   ├── httplib.h               # HTTP库（cpp-httplib）
│   └── sensor_msgs/            # DDS消息类型（ROS2兼容）
│       └── msg/dds_/
│           ├── Joy_.hpp        # Joy消息定义（手柄输入）
│           └── Joy_.cpp
│
├── idl/                        # IDL接口定义文件
│   ├── Joy_.idl                # Joy消息结构（轴数据、按钮数据）
│   ├── Header_.idl             # 标准消息头
│   └── Time_.idl               # 时间戳类型
│
├── gimbal_test_ui/             # 云台测试UI（Qt5）
│   ├── CMakeLists.txt          # Qt5项目配置
│   ├── main.cpp                # 图形界面测试工具
│   └── build/                  # 构建目录
│
├── photos/                     # 拍照存储目录（按日期分组）
│
├── build/                      # 主项目构建目录
│
├── start_all.sh                # 启动脚本（云台控制器）
├── stop_all.sh                 # 停止脚本
├── bridge_from_11057.sh        # RTSP转推脚本（推送到ZLM）
├── pack.sh                     # 打包部署脚本
│
├── add_upload.py               # Python脚本：添加图片上传功能
├── add_report.py               # Python脚本：添加拍照报告功能
├── modify_capture.py           # Python脚本：修改拍照处理逻辑
│
├── .gitignore                  # Git忽略文件
└── .pids/                      # 进程PID文件目录
```

## 核心组件

### 1. 主控制器 (joy_camera_ctrl)
- **文件**: `src/main.cpp` + `include/joy_camera_controller.h`
- **功能**: 
  - 订阅DDS Joy消息（手柄输入）
  - 通过UDP控制云卓相机云台（航向、俯仰、变焦）
  - 提供HTTP REST API接口
  - 支持可见光/热成像拍照
  - 图片上传和通知服务
  - ZLMediaKit拉流代理

### 2. 云卓协议模块 (yunzhuo_protocol)
- **文件**: `include/yunzhuo_protocol.h`
- **功能**: 云卓云台相机通信协议实现
  - 帧结构构建（帧头、地址位、数据位、校验位）
  - 云台PTZ控制命令（回中、跟随、锁头等）
  - 速度/角度控制命令
  - 拍照、变焦、视频输出设置

### 3. UDP通信模块 (camera_udp_client)
- **文件**: `include/camera_udp_client.h`
- **功能**: 与相机的UDP通信
  - 自动绑定本地网络接口
  - 接收线程处理响应数据
  - 姿态数据解析（yaw/pitch/roll）
  - 回调机制处理异步响应

### 4. 测试UI (gimbal_test_ui)
- **文件**: `gimbal_test_ui/main.cpp`
- **功能**: Qt5图形界面测试工具
  - 云台姿态控制测试
  - 实时位姿显示
  - 截帧图片显示
  - HTTP API调用测试

## 数据流

```
手柄设备 → DDS Joy消息 → 主控制器 → UDP命令 → 云卓相机
                ↓
            HTTP API ← 测试UI/外部客户端
                ↓
        RTSP视频流 → ffmpeg截帧 → 图片存储/上传
```

## 关键配置 (config.yaml)

| 参数 | 说明 | 默认值 |
|------|------|--------|
| camera.ip | 相机IP地址 | 192.168.144.108 |
| dds.domain_id | DDS域ID | 167 |
| gimbal.speed | 云台速度 | 60.0 deg/s |
| http.port | HTTP服务端口 | 8080 |
| photo_dir | 照片存储目录 | photos |

## 依赖项

### C++依赖
- CycloneDDS 0.10.5（DDS通信）
- CycloneDDS-CXX（C++封装）
- yaml-cpp（配置文件解析）
- cpp-httplib（HTTP服务器）
- iceoryx_binding_c（可选，用于进程间通信）

### 外部工具
- ffmpeg（RTSP视频流截帧）
- ZLMediaKit（RTMP转推，可选）

## 构建和部署

```bash
# 编译
mkdir build && cd build
cmake ..
make

# 运行
./start_all.sh

# 停止
./stop_all.sh

# 打包部署
./pack.sh
```

## HTTP API接口

| 端点 | 方法 | 说明 |
|------|------|------|
| `/gimbal/move` | POST | 云台姿态控制 |
| `/gimbal/center` | POST | 云台回中 |
| `/gimbal/capture` | POST | 拍照（可见光/热成像） |
| `/gimbal/pose` | GET | 获取当前位姿 |
| `/files/capture/*` | GET | 访问拍照文件 |

## 手柄按键映射

| 按键 | 功能 |
|------|------|
| D-Pad ↑↓ | 俯仰(Pitch)速度控制 |
| D-Pad ←→ | 航向(Yaw)速度控制 |
| A按钮 | 拍照（可见光） |
| Y按钮 | 拍照（热成像） |
| B按钮 | 云台回中 |
| LB按钮 | Zoom-（缩小） |
| RB按钮 | Zoom+（放大） |
