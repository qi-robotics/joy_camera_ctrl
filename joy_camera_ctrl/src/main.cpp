/**
 * 手柄控制云卓云台相机 - C++ 无界面版
 * 订阅 DDS Joy 消息，通过 UDP 控制云卓相机云台和拍照
 *
 * 手柄按键映射:
 *   D-Pad 上/下: 俯仰(Pitch)速度控制
 *   D-Pad 左/右: 航向(Yaw)速度控制
 *   A 按钮:      拍照 (可见光)
 *   Y 按钮:      拍照 (热成像)
 *   B 按钮:      云台回中
 */

#include <iostream>
#include <cstdlib>
#include <string>
#include <filesystem>

#include <yaml-cpp/yaml.h>

#include "joy_camera_controller.h"

static void loadConfig(const std::string& path, JoyCameraController::Config& cfg) {
    YAML::Node node;
    try {
        node = YAML::LoadFile(path);
    } catch (const YAML::Exception& e) {
        std::cerr << "[配置] 读取配置文件失败: " << e.what() << std::endl;
        return;
    }

    // 配置文件所在目录，用于解析相对路径
    auto parent = std::filesystem::path(path).parent_path();
    std::filesystem::path configDir = parent.empty()
        ? std::filesystem::current_path()
        : std::filesystem::absolute(parent);

    // 相机参数
    if (node["camera"]) {
        auto cam = node["camera"];
        if (cam["ip"])            cfg.cameraIp    = cam["ip"].as<std::string>();
        if (cam["port"])          cfg.cameraPort  = cam["port"].as<int>();
        if (cam["local_port"])    cfg.localPort   = cam["local_port"].as<int>();
        if (cam["rtsp_url"])      cfg.rtspUrl     = cam["rtsp_url"].as<std::string>();
        if (cam["rtsp_ir_url"])   cfg.rtspIrUrl   = cam["rtsp_ir_url"].as<std::string>();
    }

    // DDS 参数
    if (node["dds"]) {
        auto dds = node["dds"];
        if (dds["joy_topic"])         cfg.joyTopic         = dds["joy_topic"].as<std::string>();
        if (dds["domain_id"])       cfg.ddsDomainId      = dds["domain_id"].as<int>();
        if (dds["xml"]) {
            std::string xmlPath = dds["xml"].as<std::string>();
            if (!std::filesystem::path(xmlPath).is_absolute()) {
                xmlPath = (configDir / xmlPath).string();
            }
            cfg.cycloneddsUri = std::string("file://") + xmlPath;
        }
    }

    // 云台控制参数
    if (node["gimbal"]) {
        auto gim = node["gimbal"];
        if (gim["speed"])          cfg.gimbalSpeed      = gim["speed"].as<double>();
        if (gim["speed_interval"]) cfg.speedSendInterval = gim["speed_interval"].as<double>();
        if (gim["dpad_deadzone"])  cfg.dpadDeadzone     = gim["dpad_deadzone"].as<double>();
        if (gim["angle_speed"])    cfg.angleSpeed       = gim["angle_speed"].as<int>();
        if (gim["mount_mode"])     cfg.mountMode        = gim["mount_mode"].as<std::string>();
    }

    // HTTP 服务
    if (node["http"]) {
        if (node["http"]["port"]) cfg.httpPort = node["http"]["port"].as<int>();
        if (node["http"]["host"]) cfg.httpHost = node["http"]["host"].as<std::string>();
    }

    // 其他参数
    if (node["photo_dir"])              cfg.photoDir           = node["photo_dir"].as<std::string>();
    if (node["attitude_upload_host"])    cfg.attitudeUploadHost  = node["attitude_upload_host"].as<std::string>();
    if (node["capture_notify_host"])     cfg.captureNotifyHost   = node["capture_notify_host"].as<std::string>();
    if (node["capture_report_host"])      cfg.captureReportHost  = node["capture_report_host"].as<std::string>();
    if (node["image_upload_host"])       cfg.imageUploadHost     = node["image_upload_host"].as<std::string>();
    if (node["zlm_host"])              cfg.zlmHost            = node["zlm_host"].as<std::string>();


    std::cout << "[配置] 已从 " << path << " 加载配置" << std::endl;
}

int main(int argc, char* argv[]) {
    // 仅支持 --config 参数指定配置文件路径
    std::string configPath = "config.yaml";
    for (int i = 1; i < argc; ++i) {
        if (std::string(argv[i]) == "--config" && i + 1 < argc) {
            configPath = argv[++i];
        } else {
            std::cerr << "未知参数: " << argv[i] << std::endl;
            std::cerr << "用法: " << argv[0] << " [--config CONFIG_PATH]" << std::endl;
            return 1;
        }
    }

    JoyCameraController::Config cfg;
    loadConfig(configPath, cfg);

    // 创建拍照目录
    std::filesystem::create_directories(cfg.photoDir);

    JoyCameraController controller(cfg);
    controller.start();

    return 0;
}
