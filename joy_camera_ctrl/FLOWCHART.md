# joy_camera_ctrl 项目流程图

## 系统架构总览

```mermaid
graph TB
    subgraph "遥控端 (Machine B)"
        GP[🎮 手柄/摇杆]
    end

    subgraph "控制端 (Machine A) — joy_camera_ctrl"
        DDS_IN["DDS 订阅<br/>topic: rt/joy<br/>domain: 50"]
        CTRL["JoyCameraController<br/>(核心控制器)"]
        UDP_CLI["CameraUdpClient<br/>(UDP 通信)"]
        HTTP_SRV["HTTP Server<br/>(端口 8080)"]
        YUNZ["YunZhuoProtocol<br/>(协议封装)"]
    end

    subgraph "硬件设备"
        CAM["云卓云台相机<br/>192.168.144.108:5000"]
    end

    subgraph "外部服务"
        FF["ffmpeg<br/>(RTSP 截帧)"]
        ZLM["ZLMediaKit<br/>(RTMP 推流)"]
        UPLOAD["图像上传服务<br/>:8111"]
        NOTIFY["拍照通知服务<br/>:9001"]
        REPORT["拍照报告服务<br/>:8001"]
        ATT["姿态上传服务<br/>:9000"]
    end

    GP -->|"Joy 消息<br/>axes + buttons"| DDS_IN
    DDS_IN --> CTRL
    CTRL --> YUNZ
    YUNZ -->|"命令帧"| UDP_CLI
    UDP_CLI -->|"UDP :5000"| CAM
    CAM -->|"RTSP 视频流"| FF
    CTRL --> HTTP_SRV
    HTTP_SRV <-->|"HTTP API"| QTUI["Qt5 测试界面<br/>gimbal_test_ui"]
    FF --> CTRL
    CTRL -->|"上传图像"| UPLOAD
    CTRL -->|"通知"| NOTIFY
    CTRL -->|"报告"| REPORT
    CTRL -->|"姿态"| ATT
    CTRL -->|"推流注册"| ZLM
```

---

## 主程序启动流程

```mermaid
flowchart TD
    START([main.cpp 入口]) --> PARSE["解析命令行参数<br/>--config config.yaml"]
    PARSE --> LOAD_YAML["加载 config.yaml<br/>解析所有配置项"]
    LOAD_YAML --> LOAD_DDS["加载 CycloneDDS 配置<br/>cyclonedds.xml"]
    LOAD_DDS --> CREATE_DIR["创建照片存储目录"]
    CREATE_DIR --> CREATE_CTRL["创建 JoyCameraController 实例"]
    CREATE_CTRL --> INIT_CTRL["controller.init(config)"]
    INIT_CTRL --> INIT_UDP["初始化 CameraUdpClient<br/>自动绑定本地网卡"]
    INIT_UDP --> INIT_DDS["初始化 DDS Participant<br/>创建订阅者 (rt/joy)"]
    INIT_DDS --> INIT_HTTP["启动 HTTP Server 线程<br/>端口 8080"]
    INIT_HTTP --> INIT_ZLM{zlm_host<br/>是否配置?}
    INIT_ZLM -->|是| REG_PROXY["注册 RTSP→RTMP 推流代理"]
    INIT_ZLM -->|否| SEND_INIT["发送初始化命令"]
    REG_PROXY --> SEND_INIT
    SEND_INIT --> CENTER["gimbalCenter() 云台回中"]
    CENTER --> ATT_EN["gimbalAttitudeEnable(1Hz)<br/>开启姿态上报"]
    ATT_EN --> ATT_QRY["gimbalAttitudeQuery()<br/>查询姿态"]
    ATT_QRY --> LOOP["start() → loop()<br/>主循环阻塞等待信号"]
    LOOP --> WAIT["等待 SIGINT / SIGTERM"]
    WAIT --> CLEANUP["清理资源并退出"]
```

---

## 摇杆控制数据流

```mermaid
flowchart TD
    subgraph DDS层
        READER["DDS Reader<br/>reader_->take()<br/>每 10ms 读取"]
        JOY_MSG["sensor_msgs::Joy<br/>axes[8] + buttons[12]"]
    end

    subgraph 解析层
        PROC["processJoy()"]
        DEAD["死区处理<br/>deadzone = 0.15"]
        SCALE["速度缩放<br/>yaw_scale / pitch_scale"]
    end

    subgraph 按键映射
        A_BTN["buttons[0] = A<br/>📷 拍可见光照片"]
        B_BTN["buttons[1] = B<br/>🔄 云台回中"]
        Y_BTN["buttons[3] = Y<br/>📷 拍红外照片"]
        LB_BTN["buttons[4] = LB<br/>🔍 缩小"]
        RB_BTN["buttons[5] = RB<br/>🔍 放大"]
    end

    subgraph 执行层
        SPD["sendGimbalSpeed()"]
        PHOTO_V["takePhoto()"]
        PHOTO_IR["takeIrPhoto()"]
        CENTER_CMD["gimbalCenter()"]
        ZOOM_OUT["zoomOut()"]
        ZOOM_IN["zoomIn()"]
        PROTO["YunZhuoProtocol<br/>协议帧封装"]
        UDP["CameraUdpClient<br/>UDP 发送"]
    end

    READER --> JOY_MSG --> PROC
    PROC -->|"axes[6]"| DEAD --> SCALE --> SPD
    PROC -->|"axes[7]"| DEAD
    SPD --> PROTO
    PROC --> A_BTN --> PHOTO_V
    PROC --> B_BTN --> CENTER_CMD
    PROC --> Y_BTN --> PHOTO_IR
    PROC --> LB_BTN --> ZOOM_OUT
    PROC --> RB_BTN --> ZOOM_IN
    PHOTO_V --> PROTO
    PHOTO_IR --> PROTO
    CENTER_CMD --> PROTO
    ZOOM_OUT --> PROTO
    ZOOM_IN --> PROTO
    PROTO --> UDP
```

---

## 拍照流程

```mermaid
flowchart TD
    TRIGGER{"触发方式?"}
    TRIGGER -->|"A 按钮"| VIS["可见光拍照<br/>rtsp://192.168.144.108:554/stream=1"]
    TRIGGER -->|"Y 按钮"| IR["红外拍照<br/>rtsp://192.168.144.108:555/stream=2"]
    TRIGGER -->|"HTTP POST<br/>/gimbal/capture"| HTTP_CAP["HTTP 触发<br/>参数: visible / infrared"]

    VIS --> FFMPEG["ffmpeg 异步线程<br/>-rtsp_transport tcp<br/>-i &lt;rtsp_url&gt;<br/>-frames:v 1 [-vf vflip]<br/>output.jpg"]
    IR --> FFMPEG
    HTTP_CAP --> FFMPEG

    FFMPEG --> CHK{"截帧成功?"}
    CHK -->|失败| LOG_ERR["记录错误日志"]
    CHK -->|成功| STORE["存储 capture 结果<br/>latestCapture_"]

    STORE --> CONC1["并发执行以下步骤:"]
    CONC1 --> NC["notifyCapture()<br/>POST → :9001<br/>通知 UI 拍照完成"]
    CONC1 --> UP["uploadImage()<br/>POST → :8111<br/>multipart 上传图像"]
    CONC1 --> RP["sendCaptureReport()<br/>POST → :8001<br/>发送拍照报告"]
    CONC1 --> SERVE["可通过 HTTP 访问:<br/>/files/capture/&lt;date&gt;/&lt;filename&gt;"]
```

---

## HTTP API 请求流程

```mermaid
flowchart TD
    CLIENT["外部客户端<br/>(Qt5 UI / 其他)"]

    subgraph "HTTP Server (cpp-httplib)"
        ROUTE["路由分发"]
        MOVE["POST /gimbal/move<br/>{yaw, pitch, mount_mode}"]
        CENTER["POST /gimbal/center"]
        CAPTURE["POST /gimbal/capture<br/>?type=visible|infrared"]
        POSE["GET /gimbal/pose"]
        FILES["GET /files/capture/*"]
    end

    CLIENT --> ROUTE
    ROUTE --> MOVE
    ROUTE --> CENTER
    ROUTE --> CAPTURE
    ROUTE --> POSE
    ROUTE --> FILES

    MOVE -->|"解析 JSON<br/>yaw, pitch, mount_mode"| ANGLE_CMD["YunZhuoProtocol<br/>gimbalYawPitchAngle()<br/>根据 mount_mode 翻转坐标"]
    CENTER -->|"无参数"| CENTER_CMD["YunZhuoProtocol<br/>gimbalCenter()"]
    CAPTURE -->|"启动 ffmpeg"| CAP_CMD["takePhoto() 或<br/>takeIrPhoto()"]
    POSE -->|"返回缓存姿态"| POSE_RET["返回 {yaw, pitch, roll, zoom}"]
    FILES -->|"静态文件服务"| FILE_RET["返回图片文件"]

    ANGLE_CMD --> UDP["UDP → 云台"]
    CENTER_CMD --> UDP
    CAP_CMD --> ASYNC["异步执行"]
```

---

## 姿态反馈流程

```mermaid
flowchart TD
    START_UP["系统启动"] --> SEND_EN["发送 gimbalAttitudeEnable(1Hz)<br/>GAIN_ENABLE 命令"]
    SEND_EN --> SEND_QRY["发送 gimbalAttitudeQuery()<br/>GAIN_QUERY 命令"]
    SEND_QRY --> WAIT_CB["等待 CameraUdpClient<br/>接收线程回调"]

    WAIT_CB --> PARSE_GAC["解析 GAC 响应帧<br/>提取 yaw / pitch / roll"]
    PARSE_GAC --> STORE_ATT["存储到 attitude_ 成员<br/>(加锁保护)"]
    STORE_ATT --> LOOP_CHK{"持续接收?"}
    LOOP_CHK -->|是| PARSE_GAC
    LOOP_CHK -->|否| END

    subgraph "姿态使用场景"
        A_PRESS["A 按钮按下"] --> UPLOAD_ATT["uploadAttitude()<br/>POST → :9000"]
        HTTP_POSE["GET /gimbal/pose"] --> RET_ATT["返回缓存姿态"]
        HTTP_POSE --> QRY_ZOOM["查询云台变焦值<br/>gimbalZoomQuery()"]
        QRY_ZOOM --> RET_ATT
    end
```

---

## 云卓协议帧结构

```mermaid
flowchart LR
    subgraph "发送帧 (Send Frame)"
        S_HEAD["#TP (2B)<br/>帧头"]
        S_ADDR["addr (2B)<br/>地址 0x00 0x00"]
        S_CTRL["ctrl (1B)<br/>控制字段"]
        S_DATA["data (4B)<br/>数据段"]
        S_TAG["tag (1B)<br/>命令类型"]
        S_CHK["check (2B)<br/>校验和"]
    end

    subgraph "接收帧 (Recv Frame)"
        R_HEAD["#tp (2B)<br/>帧头"]
        R_ADDR["addr (2B)"]
        R_CTRL["ctrl (1B)"]
        R_DATA["data (N B)<br/>响应数据"]
        R_TAG["tag (1B)"]
        R_CHK["check (2B)"]
    end

    S_HEAD --> S_ADDR --> S_CTRL --> S_DATA --> S_TAG --> S_CHK
    R_HEAD --> R_ADDR --> R_CTRL --> R_DATA --> R_TAG --> R_CHK
```

---

## 文件目录结构

```
joy_camera_ctrl/
├── src/
│   └── main.cpp                          # 主入口
├── include/
│   ├── joy_camera_controller.h           # 核心控制器 (~1072行)
│   ├── yunzhuo_protocol.h                # 云卓协议封装
│   ├── camera_udp_client.h               # UDP 通信客户端
│   ├── httplib.h                          # cpp-httplib (第三方)
│   ├── builtin_interfaces/msg/dds_/      # DDS Time_ 类型
│   ├── std_msgs/msg/dds_/                # DDS Header_ 类型
│   └── sensor_msgs/msg/dds_/             # DDS Joy_ 类型
├── idl/                                   # CycloneDDS IDL 定义
├── gimbal_test_ui/                        # Qt5 测试界面 (独立)
├── config.yaml                            # 主配置文件
├── cyclonedds.xml                         # DDS 网络配置
├── CMakeLists.txt                         # 构建配置
├── start_all.sh                           # 启动脚本
├── stop_all.sh                            # 停止脚本
├── bridge_from_11057.sh                   # RTSP→RTMP 中继
├── pack.sh                                # 打包部署脚本
└── PROJECT_STRUCTURE.md                   # 项目结构文档
```

---

## 多线程模型

> 常驻线程（启动时创建）用蓝色标注，临时线程（按需 detach 创建）用绿色标注。

```mermaid
flowchart TD
    subgraph "常驻线程 (启动时创建)"
        MAIN["主线程<br/>loop() 主循环<br/>10ms 读取 DDS"]
        HTTP_T["HTTP Server 线程<br/>cpp-httplib 监听 :8080"]
        RECV_T["UDP 接收线程<br/>CameraUdpClient<br/>解析 GAC 姿态响应"]
    end

    subgraph "临时 Detached 线程 (按需创建)"
        CAP_T["拍照线程<br/>ffmpeg RTSP 截帧"]
        UP_T["图像上传线程<br/>POST → :8111"]
        NOTIFY_T["通知线程<br/>POST → :9001"]
        REPORT_T["报告线程<br/>POST → :8001"]
        ATT_T["姿态上传线程<br/>POST → :9000"]
    end

    MAIN -->|"启动时 spawn"| HTTP_T
    MAIN -->|"启动时 spawn"| RECV_T
    MAIN -->|"A/Y 按钮触发<br/>detached"| CAP_T
    MAIN -->|"A 按钮触发<br/>detached"| ATT_T
    CAP_T -->|"截帧成功后<br/>detached"| UP_T
    CAP_T -->|"截帧成功后<br/>detached"| NOTIFY_T
    CAP_T -->|"截帧成功后<br/>detached"| REPORT_T

    style MAIN fill:#bbf,stroke:#333
    style HTTP_T fill:#bbf,stroke:#333
    style RECV_T fill:#bbf,stroke:#333
    style CAP_T fill:#bfb,stroke:#333
    style UP_T fill:#bfb,stroke:#333
    style NOTIFY_T fill:#bfb,stroke:#333
    style REPORT_T fill:#bfb,stroke:#333
    style ATT_T fill:#bfb,stroke:#333
```
