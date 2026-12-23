#ifndef JOY_CAMERA_CONTROLLER_H
#define JOY_CAMERA_CONTROLLER_H

#include <iostream>
#include <cmath>
#include <csignal>
#include <ctime>
#include <chrono>
#include <thread>
#include <atomic>
#include <string>
#include <vector>
#include <functional>
#include <optional>
#include <filesystem>
#include <cstdlib>
#include <mutex>
#include <fstream>
#include <system_error>

#include <dds/dds.hpp>

#include "sensor_msgs/msg/dds_/Joy_.hpp"
#include "yunzhuo_protocol.h"
#include "camera_udp_client.h"
#include "httplib.h"

using Joy = sensor_msgs::msg::dds_::Joy_;

class JoyCameraController {
public:
    struct Config {
        std::string cameraIp = "192.168.144.108";
        int cameraPort = 5000;
        int localPort = 6667;
        std::string joyTopic = "rt/joy";
        std::string cycloneddsUri;
        double gimbalSpeed = 60.0;
        double speedSendInterval = 0.2;
        double dpadDeadzone = 0.3;
        std::string photoDir = "photos";
        std::string rtspUrl = "rtsp://192.168.144.108:554/stream=1";
        std::string rtspIrUrl = "rtsp://192.168.144.108:555/stream=2";
        int httpPort = 8080;
        std::string httpHost = "127.0.0.1";
        std::string imageUploadHost;
        int angleSpeed = 10;  // 角度控制速度 (0.5deg/s 单位)
        std::string attitudeUploadHost;   // A键位姿上传目标 URL，如 http://192.168.4.100:9000/api/attitude
        std::string captureNotifyHost;
        std::string captureReportHost;    // 截帧完成通知 URL，如 http://192.168.4.100:9001/api/capture
        std::string mountMode = "reverse"; // 安装模式: "normal"(正立), "invert"(吊装), "reverse"(倒装)
        std::string zlmHost;              // ZLMediaKit 服务器地址，如 192.168.8.12 (不设则不推流)
        int ddsDomainId = 0;              // DDS domain ID，需与 cyclonedds.xml 中的 Domain id 匹配
    };

    JoyCameraController(const Config& cfg)
        : cfg_(cfg), running_(false),
          yawSpeed_(0.0), pitchSpeed_(0.0),
          prevButtonA_(0), prevButtonB_(0), prevButtonY_(0), prevButtonLB_(0), prevButtonRB_(0),
          hasAttitude_(false), latestYaw_(0.0), latestPitch_(0.0), latestRoll_(0.0),
          camera_(cfg.cameraIp, cfg.cameraPort, cfg.localPort)
    {
        cameraPtr_ = &camera_;
    }

    void start() {
        std::cout << "[Controller] 正在初始化..." << std::endl;

        if (!camera_.connect()) {
            std::cerr << "[Controller] 相机连接失败，退出" << std::endl;
            return;
        }

        // 注册姿态回调，收到姿态数据后通过 HTTP POST 转发
        camera_.setAttitudeCallback([this](double yaw, double pitch, double roll) {
            this->onAttitudeReceived(yaw, pitch, roll);
        });

        // 注册通用响应回调，解析 DZM 变焦查询响应
        camera_.setResponseCallback([this](const std::string& data) {
            this->onZoomResponse(data);
        });

        if (!initDDS()) {
            std::cerr << "[Controller] DDS 初始化失败，退出" << std::endl;
            return;
        }

        // 启动时设置云台安装模式
        if (cfg_.mountMode == "invert") {
            camera_.sendCommand(YunZhuoProtocol::gimbalPTZ(YunZhuoProtocol::PTZ::INVERT_MOUNT));
            std::cout << "[云台] 已设置吊装模式" << std::endl;
        } else if (cfg_.mountMode == "reverse") {
            camera_.sendCommand(YunZhuoProtocol::gimbalPTZ(YunZhuoProtocol::PTZ::REVERSE_MOUNT));
            std::cout << "[云台] 已设置倒装模式" << std::endl;
        } else {
            std::cout << "[云台] 正立模式，不发送安装模式命令" << std::endl;
        }

        // 启动时开启视频输出(吊装/倒装模式下垂直翻转)
        const bool videoVFlip = (cfg_.mountMode == "invert" || cfg_.mountMode == "reverse");
        camera_.sendCommand(YunZhuoProtocol::setVideoOutput(false, videoVFlip, 30, 30, 2048, true));
        std::cout << "[视频] 已开启视频输出 (垂直翻转: " << (videoVFlip ? "是" : "否") << ")" << std::endl;

        // 启动时设置热成像伪彩为彩虹
        camera_.sendCommand(YunZhuoProtocol::setPseudoColor(YunZhuoProtocol::PseudoColor::RAINBOW));
        std::cout << "[伪彩] 已设置热成像伪彩: 彩虹 (05)" << std::endl;

        // 启动时开启姿态送出使能 (1Hz)
        camera_.sendCommand(YunZhuoProtocol::gimbalAttitudeEnable(1));
        camera_.sendCommand(YunZhuoProtocol::gimbalAttitudeQuery());
        std::cout << "[云台] 已开启姿态送出 (1Hz)" << std::endl;

        // 注册 ZLMediaKit 拉流代理
        initStreamProxy();

        running_ = true;

        // 启动 HTTP 服务
        if (!initHttpServer()) {
            std::cerr << "[HTTP] 服务启动失败，退出" << std::endl;
            return;
        }

        std::cout << "[Controller] 已启动，等待手柄输入..." << std::endl;
        std::cout << "  D-Pad ↑↓: 俯仰控制" << std::endl;
        std::cout << "  D-Pad ←→: 航向控制" << std::endl;
        std::cout << "  A 按钮:   拍照 (可见光)" << std::endl;
        std::cout << "  Y 按钮:   拍照 (热成像)" << std::endl;
        std::cout << "  B 按钮:   云台回中" << std::endl;
        std::cout << "  LB 按钮:  Zoom- (缩小)" << std::endl;
        std::cout << "  RB 按钮:  Zoom+ (放大)" << std::endl;
        std::cout << "  Ctrl+C:   退出" << std::endl;

        std::signal(SIGINT, &JoyCameraController::signalHandler);
        std::signal(SIGTERM, &JoyCameraController::signalHandler);

        loop();

        stopGimbal();
        if (httpServer_) { httpServer_->stop(); delete httpServer_; httpServer_ = nullptr; }
        camera_.close();
        std::cout << "[Controller] 已退出" << std::endl;
    }

    void stop() {
        running_ = false;
    }

private:
    static std::atomic<bool> s_running;

    static void signalHandler(int sig) {
        (void)sig;
        s_running = false;
    }

    bool initDDS() {
        if (!cfg_.cycloneddsUri.empty()) {
            setenv("CYCLONEDDS_URI", cfg_.cycloneddsUri.c_str(), 1);
        }

        try {
            participant_.emplace(cfg_.ddsDomainId);
            topic_.emplace(*participant_, cfg_.joyTopic);

            // 配置 DataReader QoS - Reliable 与发布端匹配，避免丢消息
            dds::sub::qos::DataReaderQos readerQos;
            readerQos << dds::core::policy::Reliability::Reliable()
                      << dds::core::policy::Durability::Volatile()
                      << dds::core::policy::History::KeepLast(10);

            subscriber_.emplace(*participant_);
            reader_.emplace(*subscriber_, *topic_, readerQos);

            std::cout << "[DDS] 已订阅 topic: " << cfg_.joyTopic << std::endl;
            return true;
        } catch (const dds::core::Exception& e) {
            std::cerr << "[DDS] 初始化异常: " << e.what() << std::endl;
            return false;
        } catch (const std::exception& e) {
            std::cerr << "[DDS] 初始化异常: " << e.what() << std::endl;
            return false;
        }
    }

    void initStreamProxy() {
        if (cfg_.zlmHost.empty()) {
            std::cout << "[ZLM] 未配置 zlm_host，跳过拉流代理" << std::endl;
            return;
        }

        std::string zlmApi = "http://" + cfg_.zlmHost;

        auto addProxy = [&](const std::string& streamName, const std::string& rtspUrl) {
            try {
                httplib::Client cli(zlmApi);
                cli.set_connection_timeout(3);
                cli.set_read_timeout(3);

                std::string body = "vhost=__defaultVhost__&app=live&stream=" + streamName
                                 + "&url=" + rtspUrl;
                auto res = cli.Post("/index/api/addStreamProxy", body, "application/x-www-form-urlencoded");
                if (res && res->status == 200) {
                    std::cout << "[ZLM] 拉流代理已注册: " << streamName
                              << " <- " << rtspUrl << std::endl;
                } else {
                    std::cerr << "[ZLM] 拉流代理注册失败: " << streamName
                              << " status=" << (res ? std::to_string(res->status) : "无响应") << std::endl;
                }
            } catch (const std::exception& e) {
                std::cerr << "[ZLM] 拉流代理异常: " << e.what() << std::endl;
            }
        };

        addProxy("camera_visible", cfg_.rtspUrl);
        addProxy("camera_ir", cfg_.rtspIrUrl);
    }

    bool initHttpServer() {
        auto* svr = new httplib::Server();
        httpServer_ = svr;

        // 静态文件服务 - 拍照文件可通过 HTTP 访问
        svr->set_mount_point("/files/capture", cfg_.photoDir);

        // POST /gimbal/move  {"pose": {"yaw": 30.0, "pitch": -15.0, "roll": 0.0}}
        svr->Post("/gimbal/move", [this](const httplib::Request& req, httplib::Response& res) {
            res.set_header("Content-Type", "application/json");

            if (req.body.empty()) {
                res.status = 400;
                res.set_content(R"({"success":false,"error":"empty body"})", "application/json");
                return;
            }

            // 简单 JSON 解析 - 先找 "pose" 对象，再从中提取 yaw/pitch
            auto parseVal = [](const std::string& json, const std::string& key) -> std::optional<double> {
                std::string search = "\"" + key + "\"";
                auto pos = json.find(search);
                if (pos == std::string::npos) return std::nullopt;
                auto colon = json.find(':', pos + search.size());
                if (colon == std::string::npos) return std::nullopt;
                size_t i = colon + 1;
                while (i < json.size() && (json[i] == ' ' || json[i] == '\t')) i++;
                std::string numStr;
                bool hasDot = false;
                bool hasSign = false;
                if (i < json.size() && (json[i] == '-' || json[i] == '+')) {
                    numStr += json[i]; i++; hasSign = true;
                }
                while (i < json.size() && (std::isdigit(json[i]) || json[i] == '.')) {
                    if (json[i] == '.') { if (hasDot) break; hasDot = true; }
                    numStr += json[i]; i++;
                }
                if (numStr.empty() || (hasSign && numStr.size() == 1)) return std::nullopt;
                try { return std::stod(numStr); } catch (...) { return std::nullopt; }
            };

            // 提取 "pose" 对象内容
            auto posePos = req.body.find("\"pose\"");
            if (posePos == std::string::npos) {
                res.status = 400;
                res.set_content(R"({"success":false,"error":"missing pose field"})", "application/json");
                return;
            }
            // 找到 pose 对象的大括号范围
            auto braceStart = req.body.find('{', posePos + 6);
            if (braceStart == std::string::npos) {
                res.status = 400;
                res.set_content(R"({"success":false,"error":"invalid pose format"})", "application/json");
                return;
            }
            int depth = 1;
            size_t braceEnd = braceStart + 1;
            while (braceEnd < req.body.size() && depth > 0) {
                if (req.body[braceEnd] == '{') depth++;
                else if (req.body[braceEnd] == '}') depth--;
                braceEnd++;
            }
            std::string poseJson = req.body.substr(braceStart, braceEnd - braceStart);

            auto yawOpt = parseVal(poseJson, "yaw");
            auto pitchOpt = parseVal(poseJson, "pitch");

            if (!yawOpt && !pitchOpt) {
                res.status = 400;
                res.set_content(R"({"success":false,"error":"need yaw and/or pitch in pose"})", "application/json");
                return;
            }

            // 先停止当前速度控制
            stopGimbal();

            // 倒装模式下，控制指令需要取反
            if (cfg_.mountMode == "reverse") {
                if (yawOpt) yawOpt = -*yawOpt;
                if (pitchOpt) pitchOpt = -*pitchOpt;
            }

            if (yawOpt) {
                camera_.sendCommand(YunZhuoProtocol::gimbalYawAngle(*yawOpt, cfg_.angleSpeed));
                std::cout << "[HTTP] 航向角度控制: yaw=" << *yawOpt << "°" << std::endl;
            }
            if (pitchOpt) {
                camera_.sendCommand(YunZhuoProtocol::gimbalPitchAngle(*pitchOpt, cfg_.angleSpeed));
                std::cout << "[HTTP] 俯仰角度控制: pitch=" << *pitchOpt << "°" << std::endl;
            }

            // 从 pose 对象中解析 focal_length 并设置变焦
            auto focalOpt = parseVal(poseJson, "focal_length");
            if (focalOpt) {
                int zoomVal = static_cast<int>(*focalOpt);
                if (zoomVal < 1) zoomVal = 1;
                if (zoomVal > 255) zoomVal = 255;
                char zoomHex[3];
                snprintf(zoomHex, sizeof(zoomHex), "%02X", zoomVal);
                camera_.sendCommand(YunZhuoProtocol::setDigitalZoom(zoomHex));
                std::cout << "[HTTP] 变焦设置: focal_length=" << zoomVal << " (数据位: " << zoomHex << ")" << std::endl;
            }

            char resp[256];
            snprintf(resp, sizeof(resp),
                     R"({"success":true,"pose":{"yaw":%.2f,"pitch":%.2f,"roll":0.00}})",
                     yawOpt.value_or(0), pitchOpt.value_or(0));
            res.set_content(resp, "application/json");
        });

        // POST /gimbal/center  云台回中
        svr->Post("/gimbal/center", [this](const httplib::Request&, httplib::Response& res) {
            gimbalCenter();
            res.set_content(R"({"ok":true,"action":"center"})", "application/json");
        });


        // POST /gimbal/capture  拍照并返回图片路径 (同步)
        // 请求体: {"camera_type":"visible"} 或 {"camera_type":"infrared"}
        svr->Post("/gimbal/capture", [this](const httplib::Request& req, httplib::Response& res) {
            res.set_header("Content-Type", "application/json");

            // 从 JSON 请求体获取 camera_type
            std::string cameraType = "visible";
            if (!req.body.empty()) {
                auto ctPos = req.body.find("\"camera_type\"");
                if (ctPos != std::string::npos) {
                    auto colon = req.body.find(':', ctPos + 13);
                    if (colon != std::string::npos) {
                        auto q1 = req.body.find('\"', colon + 1);
                        if (q1 != std::string::npos) {
                            auto q2 = req.body.find('\"', q1 + 1);
                            if (q2 != std::string::npos) {
                                cameraType = req.body.substr(q1 + 1, q2 - q1 - 1);
                            }
                        }
                    }
                }
            }

            // 选择对应的 RTSP URL
            std::string rtspUrl;
            std::string typePrefix;
            if (cameraType == "infrared") {
                if (cfg_.rtspIrUrl.empty()) {
                    res.status = 500;
                    res.set_content(R"({"success":false,"error":"infrared rtsp url not configured"})", "application/json");
                    return;
                }
                rtspUrl = cfg_.rtspIrUrl;
                typePrefix = "ir";
            } else {
                if (cfg_.rtspUrl.empty()) {
                    res.status = 500;
                    res.set_content(R"({"success":false,"error":"visible rtsp url not configured"})", "application/json");
                    return;
                }
                rtspUrl = cfg_.rtspUrl;
                typePrefix = "vis";
            }

            auto now = std::chrono::system_clock::now();
            auto timeT = std::chrono::system_clock::to_time_t(now);
            auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(
                now.time_since_epoch()) % 1000;
            struct tm tmBuf{};
            localtime_r(&timeT, &tmBuf);

            // 创建日期子目录 photos/20260615/
            char dateDir[512];
            snprintf(dateDir, sizeof(dateDir), "%s/%04d%02d%02d",
                     cfg_.photoDir.c_str(),
                     tmBuf.tm_year + 1900, tmBuf.tm_mon + 1, tmBuf.tm_mday);
            std::filesystem::create_directories(dateDir);

            char filename[512];
            snprintf(filename, sizeof(filename), "%s/%s_%04d%02d%02d_%02d%02d%02d_%03d.jpg",
                     dateDir,
                     typePrefix.c_str(),
                     tmBuf.tm_year + 1900, tmBuf.tm_mon + 1, tmBuf.tm_mday,
                     tmBuf.tm_hour, tmBuf.tm_min, tmBuf.tm_sec,
                     static_cast<int>(ms.count()));

            // 实测标定：拍照画面需水平镜像(hflip)才是正确方向
            const char* captureVf = "-vf hflip";

            char cmd[1024];
            snprintf(cmd, sizeof(cmd),
                     "ffmpeg -rtsp_transport tcp -fflags nobuffer -skip_frame nokey "
                     "-i '%s' -frames:v 1 %s -y '%s' >/dev/null 2>&1",
                     rtspUrl.c_str(),
                     captureVf,
                     filename);

            std::cout << "[拍照] 正在从" << (cameraType == "infrared" ? "红外" : "可见光") << "视频流截帧..." << std::endl;
            int ret = std::system(cmd);

            if (ret != 0 || !std::filesystem::exists(filename)) {
                res.status = 500;
                res.set_content(R"({"success":false,"error":"camera capture failed"})", "application/json");
                return;
            }

            // 相对路径用于 URL: 20260615/vis_20260615_102400_123.jpg
            char relPath[256];
            snprintf(relPath, sizeof(relPath), "%04d%02d%02d/%s_%04d%02d%02d_%02d%02d%02d_%03d.jpg",
                     tmBuf.tm_year + 1900, tmBuf.tm_mon + 1, tmBuf.tm_mday,
                     typePrefix.c_str(),
                     tmBuf.tm_year + 1900, tmBuf.tm_mon + 1, tmBuf.tm_mday,
                     tmBuf.tm_hour, tmBuf.tm_min, tmBuf.tm_sec,
                     static_cast<int>(ms.count()));

            char timestamp[64];
            strftime(timestamp, sizeof(timestamp), "%Y-%m-%dT%H:%M:%S", &tmBuf);
            snprintf(timestamp + strlen(timestamp), sizeof(timestamp) - strlen(timestamp),
                     ".%03d", static_cast<int>(ms.count()));

            std::string absPath = std::filesystem::absolute(filename).string();

            char body[1024];
            snprintf(body, sizeof(body),
                     R"({"success":true,"image_path":"%s","image_url":"http://%s:%d/files/capture/%s","timestamp":"%s","camera_type":"%s"})",
                     absPath.c_str(), cfg_.httpHost.c_str(), cfg_.httpPort, relPath, timestamp, cameraType.c_str());
            res.status = 200;
            res.set_content(body, "application/json");

            // 拍照后上传图片
            uploadImage(absPath, timestamp, cameraType);
        });


        // GET /gimbal/pose  获取云台位姿+变焦
        svr->Get("/gimbal/pose", [this](const httplib::Request&, httplib::Response& res) {
            res.set_header("Content-Type", "application/json");

            double yaw, pitch, roll;
            bool hasAttitude;
            {
                std::lock_guard<std::mutex> lock(attitudeMutex_);
                yaw = latestYaw_;
                pitch = latestPitch_;
                roll = latestRoll_;
                hasAttitude = hasAttitude_;
            }

            if (!hasAttitude) {
                res.status = 500;
                res.set_content(R"({"success":false,"error":"gimbal not connected"})", "application/json");
                return;
            }

            // 查询当前变焦值
            int focalLength = actualToIndex(queryZoomSync());

            auto now = std::chrono::system_clock::now();
            auto timeT = std::chrono::system_clock::to_time_t(now);
            auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(
                now.time_since_epoch()) % 1000;
            struct tm tmBuf{};
            localtime_r(&timeT, &tmBuf);
            char timestamp[64];
            strftime(timestamp, sizeof(timestamp), "%Y-%m-%dT%H:%M:%S", &tmBuf);
            snprintf(timestamp + strlen(timestamp), sizeof(timestamp) - strlen(timestamp),
                     ".%03d", static_cast<int>(ms.count()));

            char body[512];
            snprintf(body, sizeof(body),
                     R"({"success":true,"pose":{"yaw":%.2f,"pitch":%.2f,"roll":%.2f,"focal_length":%d},"timestamp":"%s"})",
                     yaw, pitch, roll, focalLength, timestamp);
            res.status = 200;
            res.set_content(body, "application/json");
        });

        // POST /api/task/take_photo  接收任务上下文并拍照（可见光）
        // 请求体: {"platform_media_upload_url":"...","platform_task_id":"...",
        //          "platform_execution_id":"...","platform_node_id":"...",
        //          "platform_upload_token":"可选"}
        // 图片统一保存到配置文件的 photo_dir，savePath / prefix 等字段不参与处理
        svr->Post("/api/task/take_photo", [this](const httplib::Request& req, httplib::Response& res) {
            res.set_header("Content-Type", "application/json");

            std::string mediaUpload = parseJsonString(req.body, "platform_media_upload_url").value_or("");
            std::string taskId      = parseJsonString(req.body, "platform_task_id").value_or("");
            std::string executionId = parseJsonString(req.body, "platform_execution_id").value_or("");
            std::string nodeId      = parseJsonString(req.body, "platform_node_id").value_or("");
            std::string uploadToken = parseJsonString(req.body, "platform_upload_token").value_or("");

            bool ok = false;
            if (taskId.empty() || executionId.empty() || mediaUpload.empty()) {
                std::cerr << "[任务拍照] 缺少必填字段 "
                             "(platform_task_id / platform_execution_id / platform_media_upload_url)" << std::endl;
            } else {
                VisibleCapture cr = captureVisible();
                if (!cr.ok) {
                    std::cerr << "[任务拍照] 可见光截帧失败 "
                                 "taskId=" << taskId << " executionId=" << executionId << std::endl;
                } else {
                    std::cout << "[任务拍照] 截帧成功: " << cr.absPath
                              << " taskId=" << taskId
                              << " executionId=" << executionId
                              << " nodeId=" << nodeId << std::endl;
                    uploadImageToTask(cr.absPath, mediaUpload, uploadToken,
                                      taskId, executionId, nodeId);
                    ok = true;
                }
            }

            char resp[640];
            snprintf(resp, sizeof(resp),
                     R"({"success":%s,"task_id":"%s","execution_id":"%s","node_id":"%s"})",
                     ok ? "true" : "false",
                     taskId.c_str(), executionId.c_str(), nodeId.c_str());
            res.status = 200;
            res.set_content(resp, "application/json");
        });

        // 在后台线程启动 HTTP 服务器
        std::thread([this, svr]() {
            std::cout << "[HTTP] 服务启动，监听端口: " << cfg_.httpPort << std::endl;
            if (!svr->listen("0.0.0.0", cfg_.httpPort)) {
                std::cerr << "[HTTP] 监听失败，端口可能被占用: " << cfg_.httpPort << std::endl;
            }
        }).detach();

        // 等一下确认启动成功
        std::this_thread::sleep_for(std::chrono::milliseconds(200));
        if (!svr->is_running()) {
            delete svr;
            httpServer_ = nullptr;
            return false;
        }

        return true;
    }

    void loop() {
        // 启动时先清空 DDS 缓冲区中的历史积压消息，避免首次 take() 批量处理导致误触发
        try {
            auto discarded = reader_->take();
            int discardCount = 0;
            for (const auto& s : discarded) { (void)s; discardCount++; }
            if (discardCount > 0) {
                std::cout << "[DDS] 已丢弃 " << discardCount << " 条积压消息" << std::endl;
            }
        } catch (...) {}

        auto lastAttitudeReq = std::chrono::steady_clock::now();
        const auto attitudeReqInterval = std::chrono::seconds(2);

        while (running_ && s_running) {
            if (!hasAttitude_) {
                auto now = std::chrono::steady_clock::now();
                if (now - lastAttitudeReq >= attitudeReqInterval) {
                    camera_.sendCommand(YunZhuoProtocol::gimbalAttitudeEnable(1));
                    camera_.sendCommand(YunZhuoProtocol::gimbalAttitudeQuery());
                    std::cout << "[云台] 重发姿态使能+查询" << std::endl;
                    lastAttitudeReq = now;
                }
            }

            try {
                auto samples = reader_->take();
                for (const auto& sample : samples) {
                    if (sample.info().valid()) {
                        processJoy(sample.data());
                    }
                }
            } catch (...) {}

            std::this_thread::sleep_for(std::chrono::milliseconds(10));
        }
    }

    int joyCount_ = 0;

    void processJoy(const Joy& msg) {
        
        printf("[processJoy] 接收到手柄消息\n");

        const auto& axes = msg.axes();
        const auto& buttons = msg.buttons();

        // Debug: print all button states
        {
            static int dbg = 0;
            dbg++;
            if (dbg <= 20 || dbg % 50 == 0) {
                printf("[BTN-DBG] #%d btns(%zu):", dbg, buttons.size());
                for (size_t i = 0; i < buttons.size(); i++)
                    printf(" [%zu]=%d", i, buttons[i]);
                printf("\n");
                fflush(stdout);
            }
        }

        // 前5条和之后每100条打印一次调试信息
        joyCount_++;
        if (joyCount_ <= 5 || joyCount_ % 100 == 0) {
            printf("[DEBUG] #%d axes(%zu):", joyCount_, axes.size());
            for (size_t i = 0; i < axes.size() && i < 8; i++)
                printf(" %.2f", axes[i]);
            printf("  buttons(%zu):", buttons.size());
            for (size_t i = 0; i < buttons.size() && i < 8; i++)
                printf(" %d", buttons[i]);
            printf("\n");
            fflush(stdout);
        }

        float axis6 = (axes.size() > 6) ? axes[6] : 0.0f;
        float axis7 = (axes.size() > 7) ? axes[7] : 0.0f;

        double newYaw = 0.0, newPitch = 0.0;

        // 左右方向反转，上下方向反转
        if (axis6 < -cfg_.dpadDeadzone)       newYaw  =  cfg_.gimbalSpeed;
        else if (axis6 > cfg_.dpadDeadzone)    newYaw  = -cfg_.gimbalSpeed;

        if (axis7 < -cfg_.dpadDeadzone)        newPitch = -cfg_.gimbalSpeed;
        else if (axis7 > cfg_.dpadDeadzone)    newPitch =  cfg_.gimbalSpeed;

        if (std::abs(newYaw - yawSpeed_) > 1e-6 || std::abs(newPitch - pitchSpeed_) > 1e-6) {
            printf("[旋转] axis6=%.2f axis7=%.2f → yawSpeed: %.1f→%.1f  pitchSpeed: %.1f→%.1f\n",
                   axis6, axis7, yawSpeed_, newYaw, pitchSpeed_, newPitch);
            fflush(stdout);
        }
        printf("[旋转前] yawSpeed_=%.1f pitchSpeed_=%.1f\n", yawSpeed_, pitchSpeed_);
        fflush(stdout);
        yawSpeed_ = newYaw;
        pitchSpeed_ = newPitch;
        sendGimbalSpeed();
        printf("[旋转后] yawSpeed_=%.1f pitchSpeed_=%.1f\n", yawSpeed_, pitchSpeed_);
        fflush(stdout);

        int32_t buttonA = (buttons.size() > 0) ? buttons[0] : 0;
        if (buttonA == 1 && prevButtonA_ == 0) {
            takePhoto();
            uploadAttitude();
        }
        prevButtonA_ = buttonA;

        int32_t buttonB = (buttons.size() > 1) ? buttons[1] : 0;
        if (buttonB == 1 && prevButtonB_ == 0) gimbalCenter();
        prevButtonB_ = buttonB;

        int32_t buttonY = (buttons.size() > 3) ? buttons[3] : 0;
        if (buttonY == 1 && prevButtonY_ == 0) takeIrPhoto();
        prevButtonY_ = buttonY;

        int32_t buttonLB = (buttons.size() > 4) ? buttons[4] : 0;
        if (buttonLB == 1 && prevButtonLB_ == 0) zoomOut();
        prevButtonLB_ = buttonLB;

        int32_t buttonRB = (buttons.size() > 5) ? buttons[5] : 0;
        if (buttonRB == 1 && prevButtonRB_ == 0) zoomIn();
        prevButtonRB_ = buttonRB;
    }

    void sendGimbalSpeed() {
        camera_.sendCommand(YunZhuoProtocol::gimbalYawPitchSpeed(yawSpeed_, pitchSpeed_));
    }

    void stopGimbal() {
        yawSpeed_ = 0.0;
        pitchSpeed_ = 0.0;
        camera_.sendCommand(YunZhuoProtocol::gimbalYawPitchSpeed(0.0, 0.0));
    }

    void gimbalCenter() {
        stopGimbal();
        camera_.sendCommand(YunZhuoProtocol::gimbalPTZ("05"));
        std::cout << std::endl << "[云台] 回中" << std::endl;
    }

    void zoomIn() {
        if (currentZoomIndex_ < 4) {
            currentZoomIndex_++;
        }
        char zoomHex[3];
        snprintf(zoomHex, sizeof(zoomHex), "%02X", currentZoomIndex_);
        camera_.sendCommand(YunZhuoProtocol::setDigitalZoom(zoomHex));
        std::cout << std::endl << "[变焦] Zoom+ 索引=" << currentZoomIndex_ << " (发送: " << zoomHex << ")" << std::endl;
    }

    void zoomOut() {
        if (currentZoomIndex_ > 1) {
            currentZoomIndex_--;
        }
        char zoomHex[3];
        snprintf(zoomHex, sizeof(zoomHex), "%02X", currentZoomIndex_);
        camera_.sendCommand(YunZhuoProtocol::setDigitalZoom(zoomHex));
        std::cout << std::endl << "[变焦] Zoom- 索引=" << currentZoomIndex_ << " (发送: " << zoomHex << ")" << std::endl;
    }

    void onAttitudeReceived(double yaw, double pitch, double roll) {
        // 更新存储的位姿数据
        {
            std::lock_guard<std::mutex> lock(attitudeMutex_);
            latestYaw_ = yaw;
            latestPitch_ = pitch;
            latestRoll_ = roll;
            hasAttitude_ = true;
        }
    }

    void onZoomResponse(const std::string& data) {
        auto dzmPos = data.find("DZM");
        if (dzmPos == std::string::npos) return;

        std::string zoomData = data.substr(dzmPos + 3);
        // 去掉校验位(最后2字符)
        if (zoomData.size() >= 4) {
            zoomData = zoomData.substr(0, zoomData.size() - 2);
            try {
                int zoomRaw = std::stoi(zoomData.substr(0, 2), nullptr, 16);
                int zoomVal = zoomRaw;
                std::lock_guard<std::mutex> lock(zoomMutex_);
                latestZoom_ = zoomVal;
            } catch (...) {}
        }
    }

    // 根据相机实际焦距值反向查找索引
    int actualToIndex(int actual) {
        // 已知映射: 索引 -> 实际值
        struct { int index; int actual; } table[] = {
            {1, 9}, {2, 16}, {3, 27}, {4, 45},
        };
        int bestIdx = 1;
        int bestDiff = abs(actual - table[0].actual);
        for (auto& entry : table) {
            int diff = abs(actual - entry.actual);
            if (diff < bestDiff) {
                bestDiff = diff;
                bestIdx = entry.index;
            }
        }
        return bestIdx;
    }

    int queryZoomSync() {
        camera_.sendCommand(YunZhuoProtocol::queryDigitalZoom());
        std::this_thread::sleep_for(std::chrono::milliseconds(200));
        std::lock_guard<std::mutex> lock(zoomMutex_);
        return static_cast<int>(latestZoom_);
    }

    void takePhoto() {
        if (cfg_.rtspUrl.empty()) {
            std::cerr << std::endl << "[拍照] 未配置 RTSP 地址，无法从视频流截帧" << std::endl;
            return;
        }

        // 确保拍照目录存在
        std::filesystem::create_directories(cfg_.photoDir);

        // 实测标定：拍照画面需水平镜像(hflip)才是正确方向
        const char* captureVf = "-vf hflip";

        // 生成带时间戳的文件名
        auto now = std::chrono::system_clock::now();
        auto timeT = std::chrono::system_clock::to_time_t(now);
        auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(
            now.time_since_epoch()) % 1000;
        struct tm tmBuf{};
        localtime_r(&timeT, &tmBuf);

        char dateDir[512];
        snprintf(dateDir, sizeof(dateDir), "%s/%04d%02d%02d",
                 cfg_.photoDir.c_str(),
                 tmBuf.tm_year + 1900, tmBuf.tm_mon + 1, tmBuf.tm_mday);
        std::filesystem::create_directories(dateDir);

        char filename[512];
        snprintf(filename, sizeof(filename), "%s/0_%04d%02d%02d_%02d%02d%02d_%03d.jpg",
                 dateDir,
                 tmBuf.tm_year + 1900, tmBuf.tm_mon + 1, tmBuf.tm_mday,
                 tmBuf.tm_hour, tmBuf.tm_min, tmBuf.tm_sec,
                 static_cast<int>(ms.count()));

        char relPath[256];
        snprintf(relPath, sizeof(relPath), "%04d%02d%02d/0_%04d%02d%02d_%02d%02d%02d_%03d.jpg",
                 tmBuf.tm_year + 1900, tmBuf.tm_mon + 1, tmBuf.tm_mday,
                 tmBuf.tm_year + 1900, tmBuf.tm_mon + 1, tmBuf.tm_mday,
                 tmBuf.tm_hour, tmBuf.tm_min, tmBuf.tm_sec,
                 static_cast<int>(ms.count()));

        char timestamp[64];
        strftime(timestamp, sizeof(timestamp), "%Y-%m-%dT%H:%M:%S", &tmBuf);
        snprintf(timestamp + strlen(timestamp), sizeof(timestamp) - strlen(timestamp),
                 ".%03d", static_cast<int>(ms.count()));

        // 异步执行 ffmpeg 截帧
        std::string rtspUrl = cfg_.rtspUrl;
        std::string httpHost = cfg_.httpHost;
        int httpPort = cfg_.httpPort;
        std::thread([this, filename, relPath, timestamp, rtspUrl, httpHost, httpPort, captureVf]() {
            char cmd[1024];
            snprintf(cmd, sizeof(cmd),
                     "ffmpeg -rtsp_transport tcp -fflags nobuffer -skip_frame nokey "
                     "-i '%s' -frames:v 1 %s -y '%s' >/dev/null 2>&1",
                     rtspUrl.c_str(), captureVf, filename);

            std::cout << std::endl << "[拍照] 正在从视频流截帧..." << std::endl;
            int ret = std::system(cmd);
            if (ret == 0 && std::filesystem::exists(filename)) {
                std::cout << "[拍照] 已保存: " << filename << std::endl;

                std::string absPath = std::filesystem::absolute(filename).string();
                char urlBuf[512];
                snprintf(urlBuf, sizeof(urlBuf), "http://%s:%d/files/capture/%s", httpHost.c_str(), httpPort, relPath);

                std::lock_guard<std::mutex> lock(captureMutex_);
                latestCapture_.valid = true;
                latestCapture_.imagePath = absPath;
                latestCapture_.imageUrl = urlBuf;
                latestCapture_.timestamp = timestamp;
                latestCapture_.type = "visible";

                // 通知 UI
                notifyCapture(absPath, urlBuf, timestamp, "visible");
                // 上传图片
                uploadImage(absPath, timestamp, "visible");
                // 拍照报告
                sendCaptureReport(absPath, urlBuf, "visible");
            } else {
                std::cerr << "[拍照] 截帧失败，请检查网络和 RTSP 地址: " << rtspUrl << std::endl;
            }
        }).detach();
    }

    void uploadImage(const std::string& imagePath, const std::string& timestamp, const std::string& type) {
        if (cfg_.imageUploadHost.empty()) return;
        if (!std::filesystem::exists(imagePath)) return;

        std::string hostPort = cfg_.imageUploadHost;
        std::thread([hostPort, imagePath, timestamp, type]() {
            try {
                httplib::Client cli("http://" + hostPort);
                cli.set_connection_timeout(5);
                cli.set_read_timeout(30);

                std::ifstream file(imagePath, std::ios::binary);
                if (!file.is_open()) return;
                std::string fileContent((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
                file.close();

                std::string filename = std::filesystem::path(imagePath).filename().string();
                std::string meterType = (type == "infrared") ? "thermal" : "auto";
                httplib::MultipartFormDataItems items = {
                    { "file", fileContent, filename, "image/jpeg" },
                    { "meter_type", meterType, "", "" }
                };

                auto res = cli.Post("/api/upload", items);
                if (res && res->status == 200) {
                    std::cout << "[图片上传] 成功: " << filename << std::endl;
                } else {
                    std::cerr << "[图片上传] 失败: " << hostPort
                              << " status=" << (res ? std::to_string(res->status) : "无响应") << std::endl;
                }
            } catch (const std::exception& e) {
                std::cerr << "[图片上传] 异常: " << e.what() << std::endl;
            }
        }).detach();
    }

    // 从 JSON 中解析字符串字段值（简易实现，匹配 "key":"value" 形式）
    static std::optional<std::string> parseJsonString(const std::string& json, const std::string& key) {
        std::string search = "\"" + key + "\"";
        auto pos = json.find(search);
        if (pos == std::string::npos) return std::nullopt;
        auto colon = json.find(':', pos + search.size());
        if (colon == std::string::npos) return std::nullopt;
        auto q1 = json.find('"', colon + 1);
        if (q1 == std::string::npos) return std::nullopt;
        auto q2 = json.find('"', q1 + 1);
        if (q2 == std::string::npos) return std::nullopt;
        return json.substr(q1 + 1, q2 - q1 - 1);
    }

    // 可见光截帧结果
    struct VisibleCapture {
        bool ok = false;
        std::string absPath;    // 本地绝对路径
        std::string imageUrl;   // 静态文件服务访问地址
        std::string timestamp;  // 截帧时间戳
    };

    // 从可见光 RTSP 流截帧（同步，等待 ffmpeg 执行完成）
    VisibleCapture captureVisible() {
        VisibleCapture r;
        if (cfg_.rtspUrl.empty()) {
            std::cerr << "[任务拍照] 未配置可见光 RTSP 地址" << std::endl;
            return r;
        }

        // 图片统一保存到配置文件中的 photo_dir
        std::string baseDir = cfg_.photoDir;
        std::string namePre = "vis";

        // 实测标定：拍照画面需水平镜像(hflip)才是正确方向
        const char* captureVf = "-vf hflip";

        auto now = std::chrono::system_clock::now();
        auto timeT = std::chrono::system_clock::to_time_t(now);
        auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(
            now.time_since_epoch()) % 1000;
        struct tm tmBuf{};
        localtime_r(&timeT, &tmBuf);

        // 创建保存目录（用 error_code 重载，避免目标路径无权限时抛异常导致 HTTP 500）
        std::error_code dirEc;
        if (!std::filesystem::create_directories(baseDir, dirEc) && !std::filesystem::exists(baseDir)) {
            std::cerr << "[任务拍照] 无法创建保存目录: " << baseDir
                      << " (" << dirEc.message() << ")，回退到 photoDir" << std::endl;
            baseDir = cfg_.photoDir;
            std::filesystem::create_directories(baseDir, dirEc);
        }

        char dateDir[512];
        snprintf(dateDir, sizeof(dateDir), "%s/%04d%02d%02d",
                 baseDir.c_str(),
                 tmBuf.tm_year + 1900, tmBuf.tm_mon + 1, tmBuf.tm_mday);
        if (!std::filesystem::create_directories(dateDir, dirEc) && !std::filesystem::exists(dateDir)) {
            std::cerr << "[任务拍照] 无法创建日期目录: " << dateDir
                      << " (" << dirEc.message() << ")" << std::endl;
            return r;
        }

        char filename[512];
        snprintf(filename, sizeof(filename), "%s/%s_%04d%02d%02d_%02d%02d%02d_%03d.jpg",
                 dateDir, namePre.c_str(),
                 tmBuf.tm_year + 1900, tmBuf.tm_mon + 1, tmBuf.tm_mday,
                 tmBuf.tm_hour, tmBuf.tm_min, tmBuf.tm_sec,
                 static_cast<int>(ms.count()));

        char cmd[1024];
        snprintf(cmd, sizeof(cmd),
                 "ffmpeg -rtsp_transport tcp -fflags nobuffer -skip_frame nokey "
                 "-i '%s' -frames:v 1 %s -y '%s' >/dev/null 2>&1",
                 cfg_.rtspUrl.c_str(), captureVf, filename);

        std::cout << "[任务拍照] 正在从可见光视频流截帧..." << std::endl;
        int ret = std::system(cmd);
        if (ret != 0 || !std::filesystem::exists(filename)) {
            std::cerr << "[任务拍照] 截帧失败，请检查网络和 RTSP 地址: " << cfg_.rtspUrl << std::endl;
            return r;
        }

        char relPath[256];
        snprintf(relPath, sizeof(relPath), "%04d%02d%02d/%s_%04d%02d%02d_%02d%02d%02d_%03d.jpg",
                 tmBuf.tm_year + 1900, tmBuf.tm_mon + 1, tmBuf.tm_mday,
                 namePre.c_str(),
                 tmBuf.tm_year + 1900, tmBuf.tm_mon + 1, tmBuf.tm_mday,
                 tmBuf.tm_hour, tmBuf.tm_min, tmBuf.tm_sec,
                 static_cast<int>(ms.count()));

        char timestamp[64];
        strftime(timestamp, sizeof(timestamp), "%Y-%m-%dT%H:%M:%S", &tmBuf);
        snprintf(timestamp + strlen(timestamp), sizeof(timestamp) - strlen(timestamp),
                 ".%03d", static_cast<int>(ms.count()));

        char urlBuf[512];
        snprintf(urlBuf, sizeof(urlBuf), "http://%s:%d/files/capture/%s",
                 cfg_.httpHost.c_str(), cfg_.httpPort, relPath);

        r.ok = true;
        r.absPath = std::filesystem::absolute(filename).string();
        r.imageUrl = urlBuf;
        r.timestamp = timestamp;
        return r;
    }

    // 上传图片到任务平台指定的媒体上传地址（表单字段与令牌格式遵循对接文档 3.1）
    void uploadImageToTask(const std::string& imagePath,
                           const std::string& mediaUploadUrl, const std::string& uploadToken,
                           const std::string& taskId, const std::string& executionId,
                           const std::string& nodeId) {
        if (mediaUploadUrl.empty()) return;

        std::thread([imagePath, mediaUploadUrl, uploadToken, taskId, executionId, nodeId]() {
            try {
                if (!std::filesystem::exists(imagePath)) {
                    std::cerr << "[任务拍照] 图片不存在，跳过上传: " << imagePath << std::endl;
                    return;
                }

                // 将完整 URL 拆分为 host 与 path
                std::string host, path;
                auto schemePos = mediaUploadUrl.find("://");
                size_t start = (schemePos == std::string::npos) ? 0 : schemePos + 3;
                auto slash = mediaUploadUrl.find('/', start);
                if (slash == std::string::npos) {
                    host = mediaUploadUrl.substr(start);
                    path = "/";
                } else {
                    host = mediaUploadUrl.substr(start, slash - start);
                    path = mediaUploadUrl.substr(slash);
                }

                httplib::Client cli("http://" + host);
                cli.set_connection_timeout(5);
                cli.set_read_timeout(30);

                std::ifstream file(imagePath, std::ios::binary);
                if (!file.is_open()) {
                    std::cerr << "[任务拍照] 无法打开图片: " << imagePath << std::endl;
                    return;
                }
                std::string fileContent((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
                file.close();

                std::string filename = std::filesystem::path(imagePath).filename().string();
                httplib::MultipartFormDataItems items = {
                    { "file",        fileContent, filename,   "image/jpeg" },
                    { "taskId",      taskId,      "",         "" },
                    { "executionId", executionId, "",         "" },
                    { "nodeId",      nodeId,      "",         "" }
                };

                httplib::Headers headers;
                if (!uploadToken.empty()) {
                    headers.emplace("X-Media-Token", uploadToken);
                }

                auto res = cli.Post(path, headers, items);
                if (res && res->status == 200) {
                    std::cout << "[任务拍照] 图片已上传: " << filename
                              << " taskId=" << taskId
                              << " executionId=" << executionId
                              << " nodeId=" << nodeId << std::endl;
                } else {
                    std::cerr << "[任务拍照] 图片上传失败: " << mediaUploadUrl
                              << " status=" << (res ? std::to_string(res->status) : "无响应") << std::endl;
                }
            } catch (const std::exception& e) {
                std::cerr << "[任务拍照] 上传异常: " << e.what() << std::endl;
            }
        }).detach();
    }

    void takeIrPhoto() {
        if (cfg_.rtspIrUrl.empty()) {
            std::cerr << std::endl << "[热成像拍照] 未配置红外 RTSP 地址" << std::endl;
            return;
        }

        std::filesystem::create_directories(cfg_.photoDir);

        const char* captureVf = "-vf hflip";

        auto now = std::chrono::system_clock::now();
        auto timeT = std::chrono::system_clock::to_time_t(now);
        auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(
            now.time_since_epoch()) % 1000;
        struct tm tmBuf{};
        localtime_r(&timeT, &tmBuf);

        char dateDir[512];
        snprintf(dateDir, sizeof(dateDir), "%s/%04d%02d%02d",
                 cfg_.photoDir.c_str(),
                 tmBuf.tm_year + 1900, tmBuf.tm_mon + 1, tmBuf.tm_mday);
        std::filesystem::create_directories(dateDir);

        char filename[512];
        snprintf(filename, sizeof(filename), "%s/ir_%04d%02d%02d_%02d%02d%02d_%03d.jpg",
                 dateDir,
                 tmBuf.tm_year + 1900, tmBuf.tm_mon + 1, tmBuf.tm_mday,
                 tmBuf.tm_hour, tmBuf.tm_min, tmBuf.tm_sec,
                 static_cast<int>(ms.count()));

        char relPath[256];
        snprintf(relPath, sizeof(relPath), "%04d%02d%02d/ir_%04d%02d%02d_%02d%02d%02d_%03d.jpg",
                 tmBuf.tm_year + 1900, tmBuf.tm_mon + 1, tmBuf.tm_mday,
                 tmBuf.tm_year + 1900, tmBuf.tm_mon + 1, tmBuf.tm_mday,
                 tmBuf.tm_hour, tmBuf.tm_min, tmBuf.tm_sec,
                 static_cast<int>(ms.count()));

        char timestamp[64];
        strftime(timestamp, sizeof(timestamp), "%Y-%m-%dT%H:%M:%S", &tmBuf);
        snprintf(timestamp + strlen(timestamp), sizeof(timestamp) - strlen(timestamp),
                 ".%03d", static_cast<int>(ms.count()));

        std::string rtspIrUrl = cfg_.rtspIrUrl;
        int httpPort = cfg_.httpPort;
        std::string httpHost = cfg_.httpHost;
        std::thread([this, filename, relPath, timestamp, rtspIrUrl, httpHost, httpPort, captureVf]() {
            char cmd[1024];
            snprintf(cmd, sizeof(cmd),
                     "ffmpeg -rtsp_transport tcp -fflags nobuffer -skip_frame nokey "
                     "-i '%s' -frames:v 1 %s -y '%s' >/dev/null 2>&1",
                     rtspIrUrl.c_str(), captureVf, filename);

            std::cout << std::endl << "[热成像拍照] 正在从红外视频流截帧..." << std::endl;
            int ret = std::system(cmd);
            if (ret == 0 && std::filesystem::exists(filename)) {
                std::cout << "[热成像拍照] 已保存: " << filename << std::endl;

                std::string absPath = std::filesystem::absolute(filename).string();
                char urlBuf[512];
                snprintf(urlBuf, sizeof(urlBuf), "http://%s:%d/files/capture/%s", httpHost.c_str(), httpPort, relPath);
                std::lock_guard<std::mutex> lock(captureMutex_);
                latestCapture_.valid = true;
                latestCapture_.imagePath = absPath;
                latestCapture_.imageUrl = urlBuf;
                latestCapture_.timestamp = timestamp;
                latestCapture_.type = "ir";

                // 通知 UI
                notifyCapture(absPath, urlBuf, timestamp, "ir");
                // 上传图片
                uploadImage(absPath, timestamp, "infrared");
                // 拍照报告
                sendCaptureReport(absPath, urlBuf, "infrared");
            } else {
                std::cerr << "[热成像拍照] 截帧失败，请检查红外 RTSP 地址: " << rtspIrUrl << std::endl;
            }
        }).detach();
    }

    void sendCaptureReport(const std::string& imagePath, const std::string& imageUrl, const std::string& type) {
        if (cfg_.captureReportHost.empty()) return;

        std::string hostPort = cfg_.captureReportHost;
        std::thread([hostPort, imagePath, imageUrl, type]() {
            try {
                httplib::Client cli("http://" + hostPort);
                cli.set_connection_timeout(2);
                cli.set_read_timeout(5);

                char body[512];
                snprintf(body, sizeof(body),
                         R"({"camera_type":"%s","image_path":"%s","image_url":"%s"})",
                         type.c_str(), imagePath.c_str(), imageUrl.c_str());

                auto res = cli.Post("/api/manual/capture/report", body, "application/json");
                if (res && res->status == 200) {
                    std::cout << "[拍照报告] 已发送: " << type << std::endl;
                } else {
                    std::cerr << "[拍照报告] 失败: " << hostPort
                              << " status=" << (res ? std::to_string(res->status) : "无响应") << std::endl;
                }
            } catch (const std::exception& e) {
                std::cerr << "[拍照报告] 异常: " << e.what() << std::endl;
            }
        }).detach();
    }

    void uploadAttitude() {
        if (cfg_.attitudeUploadHost.empty()) return;

        double yaw, pitch, roll;
        bool hasAttitude;
        {
            std::lock_guard<std::mutex> lock(attitudeMutex_);
            yaw = latestYaw_;
            pitch = latestPitch_;
            roll = latestRoll_;
            hasAttitude = hasAttitude_;
        }

        if (!hasAttitude) {
            std::cerr << std::endl << "[位姿上传] 尚未收到相机位姿数据，无法上传" << std::endl;
            return;
        }

        std::string hostPort = cfg_.attitudeUploadHost;
        std::thread([hostPort, yaw, pitch, roll]() {
            try {
                httplib::Client cli("http://" + hostPort);
                cli.set_connection_timeout(2);
                cli.set_read_timeout(2);

                char body[256];
                snprintf(body, sizeof(body),
                         R"({"yaw":%.2f,"pitch":%.2f,"roll":%.2f})", yaw, pitch, roll);

                auto res = cli.Post("/api/attitude", body, "application/json");
                if (res && res->status == 200) {
                    std::cout << std::endl << "[位姿上传] 成功: yaw=" << yaw
                              << "° pitch=" << pitch << "° roll=" << roll << "°" << std::endl;
                } else {
                    std::cerr << std::endl << "[位姿上传] 失败: " << hostPort
                              << " status=" << (res ? std::to_string(res->status) : "无响应") << std::endl;
                }
            } catch (const std::exception& e) {
                std::cerr << std::endl << "[位姿上传] 异常: " << e.what() << std::endl;
            }
        }).detach();
    }

    void notifyCapture(const std::string& imagePath, const std::string& imageUrl,
                        const std::string& timestamp, const std::string& type) {
        if (cfg_.captureNotifyHost.empty()) return;

        std::string hostPort = cfg_.captureNotifyHost;
        std::thread([hostPort, imagePath, imageUrl, timestamp, type]() {
            try {
                httplib::Client cli("http://" + hostPort);
                cli.set_connection_timeout(2);
                cli.set_read_timeout(5);

                char body[1024];
                snprintf(body, sizeof(body),
                         R"({"success":true,"image_path":"%s","image_url":"%s","timestamp":"%s","type":"%s"})",
                         imagePath.c_str(), imageUrl.c_str(), timestamp.c_str(), type.c_str());

                auto res = cli.Post("/api/capture", body, "application/json");
                if (res && res->status == 200) {
                    std::cout << "[截帧通知] 已发送: " << imageUrl << std::endl;
                } else {
                    std::cerr << "[截帧通知] 失败: " << hostPort
                              << " status=" << (res ? std::to_string(res->status) : "无响应") << std::endl;
                }
            } catch (const std::exception& e) {
                std::cerr << "[截帧通知] 异常: " << e.what() << std::endl;
            }
        }).detach();
    }



    static double getTimeSec() {
        auto now = std::chrono::steady_clock::now();
        return std::chrono::duration<double>(now.time_since_epoch()).count();
    }

    Config cfg_;
    std::atomic<bool> running_;
    double yawSpeed_;
    double pitchSpeed_;
    int32_t prevButtonA_;
    int32_t prevButtonB_;
    int32_t prevButtonY_;
    int32_t prevButtonLB_;
    int32_t prevButtonRB_;
    int currentZoomIndex_ = 1;
    CameraUdpClient camera_;
    CameraUdpClient* cameraPtr_ = nullptr;
    httplib::Server* httpServer_ = nullptr;

    // 存储最新位姿数据
    std::mutex attitudeMutex_;
    bool hasAttitude_;
    double latestYaw_;
    double latestPitch_;
    double latestRoll_;

    // 变焦查询
    std::mutex zoomMutex_;
    int latestZoom_ = 1;

    // 存储最新截帧结果
    std::mutex captureMutex_;
    struct CaptureResult {
        bool valid = false;
        std::string imagePath;
        std::string imageUrl;
        std::string timestamp;
        std::string type;  // "visible" or "ir"
    };
    CaptureResult latestCapture_;


    // DDS 对象 (使用 std::optional 因为 CycloneDDS C++ 不允许 operator new)
    std::optional<dds::domain::DomainParticipant> participant_;
    std::optional<dds::topic::Topic<Joy>> topic_;
    std::optional<dds::sub::Subscriber> subscriber_;
    std::optional<dds::sub::DataReader<Joy>> reader_;
};

std::atomic<bool> JoyCameraController::s_running{true};

#endif // JOY_CAMERA_CONTROLLER_H
