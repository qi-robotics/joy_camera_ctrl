#ifndef CAMERA_UDP_CLIENT_H
#define CAMERA_UDP_CLIENT_H

#include <string>
#include <cstring>
#include <iostream>
#include <thread>
#include <mutex>
#include <atomic>
#include <functional>
#include <arpa/inet.h>
#include <net/if.h>
#include <ifaddrs.h>
#include <unistd.h>
#include "yunzhuo_protocol.h"

class CameraUdpClient {
public:
    // 姿态回调: (yaw_deg, pitch_deg, roll_deg)
    using AttitudeCallback = std::function<void(double, double, double)>;

    // 通用响应回调: (response_data)
    using ResponseCallback = std::function<void(const std::string&)>;

    CameraUdpClient(const std::string& ip = "192.168.144.108",
                    int port = 5000, int localPort = 6667, double timeout = 2.0)
        : cameraIp_(ip), cameraPort_(port), localPort_(localPort),
          timeout_(timeout), sockfd_(-1), connected_(false), receiving_(false) {}

    ~CameraUdpClient() { close(); }

    void setAttitudeCallback(AttitudeCallback cb) { attitudeCb_ = std::move(cb); }
    void setResponseCallback(ResponseCallback cb) { responseCb_ = std::move(cb); }

    bool connect() {
        sockfd_ = socket(AF_INET, SOCK_DGRAM, 0);
        if (sockfd_ < 0) {
            std::cerr << "[Camera] socket() 失败: " << strerror(errno) << std::endl;
            return false;
        }

        int opt = 1;
        setsockopt(sockfd_, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));

        // 自动查找与相机同网段的本地IP绑定 (参考 yunzhuo_camera)
        uint32_t cameraNetAddr = 0;
        {
            struct in_addr camAddr;
            if (inet_pton(AF_INET, cameraIp_.c_str(), &camAddr) == 1) {
                cameraNetAddr = camAddr.s_addr;
            }
        }

        std::string bindIp = "0.0.0.0";
        struct ifaddrs *ifaddr = nullptr;
        if (getifaddrs(&ifaddr) == 0 && ifaddr) {
            for (auto ifa = ifaddr; ifa; ifa = ifa->ifa_next) {
                if (!ifa->ifa_addr || ifa->ifa_addr->sa_family != AF_INET) continue;
                if (!(ifa->ifa_flags & IFF_UP) || (ifa->ifa_flags & IFF_LOOPBACK)) continue;

                auto *sa = reinterpret_cast<struct sockaddr_in*>(ifa->ifa_addr);
                auto *mask = reinterpret_cast<struct sockaddr_in*>(ifa->ifa_netmask);

                if (cameraNetAddr && mask->sin_addr.s_addr != 0) {
                    if ((sa->sin_addr.s_addr & mask->sin_addr.s_addr) ==
                        (cameraNetAddr & mask->sin_addr.s_addr)) {
                        char ip[INET_ADDRSTRLEN];
                        inet_ntop(AF_INET, &sa->sin_addr, ip, sizeof(ip));
                        bindIp = ip;
                        break;
                    }
                }
            }
            freeifaddrs(ifaddr);
        }

        struct sockaddr_in localAddr{};
        localAddr.sin_family = AF_INET;
        localAddr.sin_port = htons(localPort_);
        inet_pton(AF_INET, bindIp.c_str(), &localAddr.sin_addr);

        if (bind(sockfd_, reinterpret_cast<struct sockaddr*>(&localAddr), sizeof(localAddr)) < 0) {
            std::cerr << "[Camera] bind() 失败: " << strerror(errno) << std::endl;
            ::close(sockfd_);
            sockfd_ = -1;
            return false;
        }

        struct timeval tv{};
        tv.tv_sec = static_cast<time_t>(timeout_);
        tv.tv_usec = static_cast<suseconds_t>((timeout_ - (int)timeout_) * 1000000);
        setsockopt(sockfd_, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof(tv));

        // 设置目标地址
        memset(&cameraAddr_, 0, sizeof(cameraAddr_));
        cameraAddr_.sin_family = AF_INET;
        cameraAddr_.sin_port = htons(cameraPort_);
        inet_pton(AF_INET, cameraIp_.c_str(), &cameraAddr_.sin_addr);

        std::cout << "[Camera] UDP 已绑定 " << bindIp << ":" << localPort_
                  << " -> " << cameraIp_ << ":" << cameraPort_ << std::endl;

        // 连接验证
        std::string verCmd = YunZhuoProtocol::queryVersion();
        sendCommand(verCmd);
        char buf[1024];
        struct sockaddr_in fromAddr{};
        socklen_t fromLen = sizeof(fromAddr);
        ssize_t n = recvfrom(sockfd_, buf, sizeof(buf) - 1, 0,
                             reinterpret_cast<struct sockaddr*>(&fromAddr), &fromLen);
        if (n > 0) {
            buf[n] = '\0';
            std::cout << "[Camera] 连接验证成功: " << buf << std::endl;
        } else {
            std::cout << "[Camera] 连接验证超时，但继续运行" << std::endl;
        }

        connected_ = true;

        // 启动接收线程
        startReceiveThread();

        return true;
    }

    void sendCommand(const std::string& cmd) {
        std::lock_guard<std::mutex> lock(mutex_);
        if (sockfd_ < 0) return;
        sendto(sockfd_, cmd.c_str(), cmd.size(), 0,
               reinterpret_cast<struct sockaddr*>(&cameraAddr_), sizeof(cameraAddr_));
    }

    void close() {
        receiving_ = false;
        if (recvThread_.joinable()) recvThread_.join();
        if (sockfd_ >= 0) {
            ::close(sockfd_);
            sockfd_ = -1;
        }
        connected_ = false;
        std::cout << "[Camera] 已断开连接" << std::endl;
    }

    bool isConnected() const { return connected_; }

private:
    void startReceiveThread() {
        receiving_ = true;
        recvThread_ = std::thread([this]() {
            char buf[2048];
            while (receiving_ && sockfd_ >= 0) {
                struct sockaddr_in fromAddr{};
                socklen_t fromLen = sizeof(fromAddr);
                ssize_t n = recvfrom(sockfd_, buf, sizeof(buf) - 1, 0,
                                     reinterpret_cast<struct sockaddr*>(&fromAddr), &fromLen);
                if (n <= 0) continue;
                buf[n] = '\0';

                std::string data(buf, n);
                static int _recvCnt = 0;
                _recvCnt++;
                if (_recvCnt <= 10 || _recvCnt % 50 == 0) {
                    char fromIp[INET_ADDRSTRLEN];
                    inet_ntop(AF_INET, &fromAddr.sin_addr, fromIp, sizeof(fromIp));
                    std::cout << "[UDP-RECV] #" << _recvCnt << " from=" << fromIp
                              << ":" << ntohs(fromAddr.sin_port)
                              << " len=" << n << " hex=";
                    for (int _i = 0; _i < std::min((ssize_t)80, n); _i++) printf("%02X ", (uint8_t)buf[_i]);
                    std::cout << std::endl;
                }
                if (responseCb_) responseCb_(data);
                parseAttitudeResponse(data);
            }
        });
    }

    // 解析 GAC 姿态响应 (参考 yunzhuo_camera 固定偏移解析)
    // 格式: #tpUGCrGAC{yaw4}{pitch4}{roll4}{checksum2}
    void parseAttitudeResponse(const std::string& data) {
        auto gacPos = data.find("GAC");
        if (gacPos == std::string::npos) return;

        // GAC 之后直接取数据位，去掉最后2字符校验
        std::string attData = data.substr(gacPos + 3);
        if (attData.size() < 14) return;  // 至少 12字符数据 + 2字符校验
        attData = attData.substr(0, attData.size() - 2);  // 去掉校验位

        if (attData.size() < 12) return;

        auto parseHexAngle = [](const std::string& hex) -> double {
            try {
                uint16_t raw = static_cast<uint16_t>(std::stoul(hex, nullptr, 16));
                return static_cast<int16_t>(raw) / 100.0;
            } catch (...) { return 0.0; }
        };

        double yaw   = parseHexAngle(attData.substr(0, 4));
        double pitch = parseHexAngle(attData.substr(4, 4));
        double roll  = parseHexAngle(attData.substr(8, 4));

        if (attitudeCb_) attitudeCb_(yaw, pitch, roll);
    }

    std::string cameraIp_;
    int cameraPort_;
    int localPort_;
    double timeout_;
    int sockfd_;
    bool connected_;
    struct sockaddr_in cameraAddr_;
    std::mutex mutex_;

    std::atomic<bool> receiving_;
    std::thread recvThread_;
    AttitudeCallback attitudeCb_;
    ResponseCallback responseCb_;
};

#endif // CAMERA_UDP_CLIENT_H
