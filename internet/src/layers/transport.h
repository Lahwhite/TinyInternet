#pragma once

#include <cstdint>
#include <string>

// TCP 标志位
enum TcpFlag : uint8_t {
    FIN = 0x01,
    SYN = 0x02,
    RST = 0x04,
    PSH = 0x08,
    ACK = 0x10,
    URG = 0x20,
};

// TCP 报文头（20字节，不含选项）
struct TcpHeader {
    uint16_t srcPort;      // 源端口
    uint16_t dstPort;      // 目的端口
    uint32_t seqNum;       // 序号
    uint32_t ackNum;       // 确认号
    uint8_t  dataOffset;   // 头部长度（高4位，单位4字节）+ 保留位
    uint8_t  flags;        // 标志位（URG ACK PSH RST SYN FIN）
    uint16_t window;       // 接收窗口大小
    uint16_t checksum;     // 校验和
    uint16_t urgentPtr;    // 紧急指针
};

// UDP 报文头（8字节，固定长度）
struct UdpHeader {
    uint16_t srcPort;      // 源端口
    uint16_t dstPort;      // 目的端口
    uint16_t length;       // UDP报文总长度（头部+数据）
    uint16_t checksum;     // 校验和
};