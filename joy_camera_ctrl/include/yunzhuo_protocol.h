#ifndef YUNZHUO_PROTOCOL_H
#define YUNZHUO_PROTOCOL_H

/**
 * 云卓云台相机协议 V1.1.6 C++ 实现（无 Qt 依赖）
 * 帧结构: 帧头(3) + 地址位(2) + 数据长度(1) + 控制位(1) + 标识位(3) + Data + 校验位(2)
 */

#include <string>
#include <cstdint>
#include <cstdio>
#include <sstream>
#include <iomanip>

namespace YunZhuoProtocol {

// 地址位
constexpr char ADDR_UART   = 'U';
constexpr char ADDR_GIMBAL = 'G';
constexpr char ADDR_SYS    = 'D';

// 控制位
constexpr char CTRL_READ  = 'r';
constexpr char CTRL_WRITE = 'w';

// 计算校验位
inline std::string calculateChecksum(const std::string& cmd) {
    int sum = 0;
    for (char c : cmd) sum += static_cast<uint8_t>(c);
    sum &= 0xFF;
    char buf[3];
    snprintf(buf, sizeof(buf), "%02X", sum);
    return buf;
}

// 构建定长命令帧 #TP
inline std::string buildCommand(char srcAddr, char dstAddr, int dataLen,
                                 char ctrl, const std::string& tag,
                                 const std::string& data) {
    char header[16];
    snprintf(header, sizeof(header), "#TP%c%c%X%c%s", srcAddr, dstAddr,
             dataLen, ctrl, tag.c_str());
    std::string cmd = std::string(header) + data;
    return cmd + calculateChecksum(cmd);
}

// 构建变长命令帧 #tp
inline std::string buildVarCommand(char srcAddr, char dstAddr, int dataLen,
                                    char ctrl, const std::string& tag,
                                    const std::string& data) {
    char header[16];
    snprintf(header, sizeof(header), "#tp%c%c%X%c%s", srcAddr, dstAddr,
             dataLen, ctrl, tag.c_str());
    std::string cmd = std::string(header) + data;
    return cmd + calculateChecksum(cmd);
}

// 有符号速度 → 2字符HEX (单位: 0.5°/s)
inline std::string speedToHex(double speed) {
    int8_t val = static_cast<int8_t>(speed * 2);
    uint8_t uval = static_cast<uint8_t>(val);
    char buf[3];
    snprintf(buf, sizeof(buf), "%02X", uval);
    return buf;
}

// 有符号角度 → 4字符HEX (单位: 0.01°)
inline std::string angleToHex(double angle) {
    int16_t val = static_cast<int16_t>(angle * 100);
    uint16_t uval = static_cast<uint16_t>(val);
    char buf[5];
    snprintf(buf, sizeof(buf), "%04X", uval);
    return buf;
}

// 无符号速度 → 2字符HEX (0~127)
inline std::string uSpeedToHex(int speed) {
    char buf[3];
    snprintf(buf, sizeof(buf), "%02X", speed);
    return buf;
}

// ---- 便捷命令 ----

// PTZ 云台控制命令数据位
namespace PTZ {
    constexpr const char* STOP          = "00";
    constexpr const char* UP            = "01";
    constexpr const char* DOWN          = "02";
    constexpr const char* LEFT          = "03";
    constexpr const char* RIGHT         = "04";
    constexpr const char* CENTER        = "05";  // 回中
    constexpr const char* FOLLOW        = "06";  // 跟随
    constexpr const char* LOCK          = "07";  // 锁头
    constexpr const char* FOLLOW_LOCK_SWITCH = "08"; // 跟随锁头切换
    constexpr const char* CALIBRATE     = "09";  // 云台校准
    constexpr const char* INVERT_MOUNT  = "0A";  // 云台吊装
    constexpr const char* REVERSE_MOUNT = "0B";  // 云台倒装
    constexpr const char* HORIZ_CAL     = "0C";  // 水平校准
    constexpr const char* VERT_CAL      = "0D";  // 垂直校准
}

// 云台PTZ控制
inline std::string gimbalPTZ(const char* ptzCmd) {
    return buildCommand(ADDR_UART, ADDR_GIMBAL, 2, CTRL_WRITE, "PTZ", ptzCmd);
}

// 航向速度控制 (deg/s)
inline std::string gimbalYawSpeed(double speed) {
    return buildCommand(ADDR_UART, ADDR_GIMBAL, 2, CTRL_WRITE, "GSY", speedToHex(speed));
}

// 俯仰速度控制 (deg/s)
inline std::string gimbalPitchSpeed(double speed) {
    return buildCommand(ADDR_UART, ADDR_GIMBAL, 2, CTRL_WRITE, "GSP", speedToHex(speed));
}

// 航向&俯仰联合速度控制
inline std::string gimbalYawPitchSpeed(double yawSpeed, double pitchSpeed) {
    std::string data = speedToHex(yawSpeed) + speedToHex(pitchSpeed);
    return buildCommand(ADDR_UART, ADDR_GIMBAL, 4, CTRL_WRITE, "GSM", data);
}

// 航向角度控制
inline std::string gimbalYawAngle(double angle, int speed) {
    std::string data = angleToHex(angle) + uSpeedToHex(speed);
    return buildCommand(ADDR_UART, ADDR_GIMBAL, 6, CTRL_WRITE, "GAY", data);
}

// 俯仰角度控制
inline std::string gimbalPitchAngle(double angle, int speed) {
    std::string data = angleToHex(angle) + uSpeedToHex(speed);
    return buildCommand(ADDR_UART, ADDR_GIMBAL, 6, CTRL_WRITE, "GAP", data);
}

// 查询版本
inline std::string queryVersion() {
    return buildCommand(ADDR_UART, ADDR_SYS, 2, CTRL_READ, "VER", "00");
}

// 姿态使能
inline std::string gimbalAttitudeEnable(int freqHz) {
    char data[3];
    snprintf(data, sizeof(data), "%02X", freqHz);
    return buildCommand(ADDR_UART, ADDR_GIMBAL, 2, CTRL_WRITE, "GAA", data);
}

// 姿态读取 (GAC read)
inline std::string gimbalAttitudeQuery() {
    return buildCommand(ADDR_UART, ADDR_GIMBAL, 2, CTRL_READ, "GAC", "00");
}

// 视频输出参数设置 (变长命令)
// 数据格式(6字节): [0]=hFlip<<4|vFlip, [1]=fps, [2]=gop, [3]=bitrate高字节, [4]=bitrate低字节, [5]=enable
inline std::string setVideoOutput(bool hFlip, bool vFlip, int fps, int gop, int bitrate, bool enable) {
    int mirrorByte = (hFlip ? 0x10 : 0x00) | (vFlip ? 0x01 : 0x00);
    char data[13];
    snprintf(data, sizeof(data), "%02X%02X%02X%02X%02X%02X",
             mirrorByte, fps, gop,
             (bitrate >> 8) & 0xFF, bitrate & 0xFF,
             enable ? 1 : 0);
    return buildVarCommand(ADDR_UART, ADDR_SYS, 0x0C, CTRL_WRITE, "VOM", data);
}


// DZM 数码变焦
namespace DZM {
    constexpr const char* ZOOM_1X    = "01";
    constexpr const char* ZOOM_2X    = "02";
    constexpr const char* ZOOM_3X    = "03";
    constexpr const char* ZOOM_4X    = "04";
    constexpr const char* ZOOM_PLUS  = "0A";
    constexpr const char* ZOOM_MINUS = "0B";
}

// 数码变焦设置
inline std::string setDigitalZoom(const char* zoom) {
    return buildCommand(ADDR_UART, ADDR_SYS, 2, CTRL_WRITE, "DZM", zoom);
}

// 数码变焦查询
inline std::string queryDigitalZoom() {
    return buildCommand(ADDR_UART, ADDR_SYS, 2, CTRL_READ, "DZM", "00");
}

// 热成像伪彩设置 (数据位为伪彩编码，如 "01"白热 "03"棕褐 "04"铁红 "05"彩虹 "08"红热)
// 伪彩编码常量
namespace PseudoColor {
    constexpr const char* WHITE_HOT = "01";  // 白热
    constexpr const char* SEPIA     = "03";  // 棕褐
    constexpr const char* IRON_RED  = "04";  // 铁红
    constexpr const char* RAINBOW   = "05";  // 彩虹
    constexpr const char* BLACK_HOT = "0B";  // 黑热
    constexpr const char* RED_HOT   = "08";  // 红热
}
inline std::string setPseudoColor(const char* colorCode) {
    return buildCommand(ADDR_UART, ADDR_SYS, 2, CTRL_WRITE, "IMG", colorCode);
}

} // namespace YunZhuoProtocol

#endif // YUNZHUO_PROTOCOL_H
