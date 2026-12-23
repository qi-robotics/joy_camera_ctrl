#!/usr/bin/env python3
# 读取文件
with open('/home/user/workspace/joy_camera_ctrl/include/joy_camera_controller.h', 'r') as f:
    lines = f.readlines()

# 新的 capture 处理器代码
new_capture_code = '''        // POST /gimbal/capture  拍照并返回图片路径 (同步)
        // 参数: camera_type=visible|infrared
        svr->Post("/gimbal/capture", [this](const httplib::Request& req, httplib::Response& res) {
            res.set_header("Content-Type", "application/json");

            // 获取 camera_type 参数
            std::string cameraType = "visible"; // 默认可见光
            if (req.has_param("camera_type")) {
                cameraType = req.get_param_value("camera_type");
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

            // 吊装/倒装模式下垂直翻转
            bool vFlip = (cfg_.mountMode == "invert" || cfg_.mountMode == "reverse");

            char cmd[1024];
            snprintf(cmd, sizeof(cmd),
                     "ffmpeg -rtsp_transport tcp -fflags nobuffer -skip_frame nokey "
                     "-i '%s' -frames:v 1 %s -y '%s' >/dev/null 2>&1",
                     rtspUrl.c_str(),
                     vFlip ? "-vf vflip" : "",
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
                     R"({"success":true,"image_path":"%s","image_url":"http://127.0.0.1:%d/files/capture/%s","timestamp":"%s","camera_type":"%s"})",
                     absPath.c_str(), cfg_.httpPort, relPath, timestamp, cameraType.c_str());
            res.status = 200;
            res.set_content(body, "application/json");
        });
'''

# 找到需要替换的行范围
start_line = None
end_line = None
for i, line in enumerate(lines):
    if 'POST /gimbal/capture' in line and start_line is None:
        start_line = i
    if start_line is not None and line.strip() == '});' and i > start_line + 10:
        end_line = i
        break

if start_line is not None and end_line is not None:
    # 替换代码
    new_lines = lines[:start_line] + [new_capture_code + '\n'] + lines[end_line+1:]

    # 写回文件
    with open('/home/user/workspace/joy_camera_ctrl/include/joy_camera_controller.h', 'w') as f:
        f.writelines(new_lines)

    print(f'Successfully replaced lines {start_line+1} to {end_line+1}')
else:
    print('Could not find capture handler')