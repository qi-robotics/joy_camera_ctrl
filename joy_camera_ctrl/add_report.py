#!/usr/bin/env python3

import re

# 读取文件内容
with open('/home/user/joy_camera_ctrl_deploy/include/joy_camera_controller.h', 'r') as f:
    content = f.read()

# 在 uploadImage 函数后添加 reportCapture 函数
report_capture_func = '''
    void reportCapture(const std::string& cameraType, const std::string& imagePath, const std::string& imageUrl) {
        if (cfg_.captureReportUrl.empty()) return;

        std::string url = cfg_.captureReportUrl;
        std::thread([url, cameraType, imagePath, imageUrl]() {
            try {
                std::string scheme = "http://";
                auto schemePos = url.find(scheme);
                if (schemePos != 0) return;
                std::string rest = url.substr(scheme.size());

                auto slashPos = rest.find('/');
                std::string hostPort = (slashPos == std::string::npos) ? rest : rest.substr(0, slashPos);
                std::string path = (slashPos == std::string::npos) ? "/" : rest.substr(slashPos);

                httplib::Client cli(scheme + hostPort);
                cli.set_connection_timeout(5);
                cli.set_read_timeout(10);

                char body[1024];
                snprintf(body, sizeof(body),
                         R"({"camera_type":"%s","image_path":"%s","image_url":"%s"})",
                         cameraType.c_str(), imagePath.c_str(), imageUrl.c_str());

                auto res = cli.Post(path, body, "application/json");
                if (res && res->status == 200) {
                    std::cout << "[拍照报告] 成功: " << imageUrl << std::endl;
                } else {
                    std::cerr << "[拍照报告] 失败: " << url
                              << " status=" << (res ? std::to_string(res->status) : "无响应") << std::endl;
                }
            } catch (const std::exception& e) {
                std::cerr << "[拍照报告] 异常: " << e.what() << std::endl;
            }
        }).detach();
    }
'''

# 找到 uploadImage 函数的结束位置并添加 reportCapture 函数
pattern = r'(void uploadImage\(.*?\}\s*\}\s*\})'
replacement = r'\1\n' + report_capture_func

content = re.sub(pattern, replacement, content, flags=re.DOTALL)

# 保存修改
with open('/home/user/joy_camera_ctrl_deploy/include/joy_camera_controller.h', 'w') as f:
    f.write(content)

print("已添加 reportCapture 函数")