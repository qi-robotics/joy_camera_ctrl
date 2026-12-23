#!/usr/bin/env python3

import re

# 读取文件内容
with open('/home/user/joy_camera_ctrl_deploy/include/joy_camera_controller.h', 'r') as f:
    content = f.read()

# 在 notifyCapture 函数后添加 uploadImage 函数
upload_image_func = '''
    void uploadImage(const std::string& imagePath) {
        if (cfg_.imageUploadUrl.empty()) return;

        std::string url = cfg_.imageUploadUrl;
        std::thread([url, imagePath]() {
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

                // 读取图片文件
                std::ifstream file(imagePath, std::ios::binary);
                if (!file) {
                    std::cerr << "[图片上传] 无法读取文件: " << imagePath << std::endl;
                    return;
                }
                std::vector<char> fileContent((std::istreambuf_iterator<char>(file)),
                                              std::istreambuf_iterator<char>());

                // 提取文件名
                auto lastSlash = imagePath.rfind('/');
                std::string fileName = (lastSlash != std::string::npos) ? imagePath.substr(lastSlash + 1) : imagePath;

                // 构建 multipart/form-data
                httplib::MultipartFormDataItems items = {
                    { "file", fileName, std::string(fileContent.begin(), fileContent.end()), "image/jpeg" }
                };

                auto res = cli.Post(path, items);
                if (res && res->status == 200) {
                    std::cout << "[图片上传] 成功: " << imagePath << std::endl;
                    std::cout << "[图片上传] 响应: " << res->body << std::endl;
                } else {
                    std::cerr << "[图片上传] 失败: " << url
                              << " status=" << (res ? std::to_string(res->status) : "无响应") << std::endl;
                }
            } catch (const std::exception& e) {
                std::cerr << "[图片上传] 异常: " << e.what() << std::endl;
            }
        }).detach();
    }
'''

# 找到 notifyCapture 函数的结束位置并添加 uploadImage 函数
pattern = r'(void notifyCapture\(.*?\}\s*\}\s*\})'
replacement = r'\1\n' + upload_image_func

content = re.sub(pattern, replacement, content, flags=re.DOTALL)

# 保存修改
with open('/home/user/joy_camera_ctrl_deploy/include/joy_camera_controller.h', 'w') as f:
    f.write(content)

print("已添加 uploadImage 函数")
