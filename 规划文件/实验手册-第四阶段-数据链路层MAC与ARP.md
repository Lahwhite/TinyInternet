# 实验手册 · 第四阶段：数据链路层 —— MAC 与 ARP

> **阶段目标：** 手工定义以太网帧结构，实现 ARP 协议模拟（广播请求、单播应答、ARP 缓存），并模拟交换机转发表的自学习过程。  
> **预计时间：** 1周，每天约1小时  
> **前置条件：** 第三阶段全部完成，网络层工具已能正常运行

---

## 本阶段涉及的文件变动

```
internet/
└── src/
    ├── main.cpp                    ← 更新：增加数据链路层演示入口
    └── layers/
        ├── network.h/cpp           ← 无需修改
        └── datalink.h/cpp          ← 本阶段新建
```

---

## 背景知识：数据链路层做什么

网络层解决了"跨越整个互联网如何找到路径"，但在每一段具体的链路（比如你的电脑到路由器这一段）上，数据是怎么传的？这是数据链路层的职责：

- **帧封装**：把网络层的 IP 数据报加上帧头和帧尾，形成以太网帧
- **MAC 寻址**：在局域网内，用 MAC 地址（不是 IP 地址）标识每台设备
- **错误检测**：通过 FCS（帧校验序列/CRC）检测帧在传输中是否损坏

**一个关键问题：** 我知道对方的 IP 是 192.168.1.1，但不知道它的 MAC 地址，怎么发帧？→ 这就是 ARP 协议要解决的问题。

---

## 实验一：以太网帧结构

### 目标
用 C++ `struct` 定义以太网帧头结构，理解每个字段的含义，实现帧的封装与打印。

### 背景知识：以太网帧格式

```
+------------------+------------------+--------+--------+---------+
|  目的 MAC (6字节) |  源 MAC (6字节)  | 类型(2)|  数据  | FCS(4)  |
+------------------+------------------+--------+--------+---------+
```

字段含义：

| 字段 | 大小 | 含义 |
|------|------|------|
| 目的 MAC | 6字节 | 接收方 MAC 地址，FF:FF:FF:FF:FF:FF 表示广播 |
| 源 MAC | 6字节 | 发送方 MAC 地址 |
| 类型 | 2字节 | 上层协议类型：0x0800=IPv4，0x0806=ARP，0x86DD=IPv6 |
| 数据 | 46-1500字节 | 载荷（IP 数据报或 ARP 报文） |
| FCS | 4字节 | 帧校验序列（CRC-32），用于错误检测 |

**MAC 地址：** 48位（6字节），通常写成 `AA:BB:CC:DD:EE:FF`，由网卡硬件唯一确定，前3字节是厂商 OUI，后3字节是设备序号。

### 步骤

**1. 新建 `src/layers/datalink.h`**

```cpp
#pragma once
#include <cstdint>
#include <string>
#include <array>

// MAC 地址类型（6字节）
using MacAddr = std::array<uint8_t, 6>;

// 广播 MAC 地址
const MacAddr BROADCAST_MAC = {0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF};

// 以太网帧头（14字节）
struct EthernetHeader {
    MacAddr  dstMac;       // 目的 MAC
    MacAddr  srcMac;       // 源 MAC
    uint16_t etherType;    // 类型字段
};

// 以太类型枚举
enum class EtherType : uint16_t {
    IPv4 = 0x0800,
    ARP  = 0x0806,
    IPv6 = 0x86DD,
};

// 工具函数
std::string macToString(const MacAddr& mac);        // AA:BB:CC:DD:EE:FF
MacAddr     stringToMac(const std::string& mac);    // "AA:BB:CC:DD:EE:FF" → MacAddr
bool        isBroadcast(const MacAddr& mac);

// 打印以太网帧信息
void printEthernetFrame(const EthernetHeader& hdr, const std::string& payload);
```

**2. 新建 `src/layers/datalink.cpp`**

实现 `macToString`：
```
把 6 个字节转成 "XX:XX:XX:XX:XX:XX" 格式
提示：使用 snprintf 或手动拼接，注意每个字节用 %02X（补零、大写十六进制）
```

实现 `printEthernetFrame`：
```
[链路层] 以太网帧
[链路层]   目的MAC:  FF:FF:FF:FF:FF:FF  (广播)
[链路层]   源  MAC:  AA:BB:CC:00:00:01
[链路层]   类  型:  0x0806 (ARP)
[链路层]   载  荷:  28字节
```

**3. 更新 `CMakeLists.txt` 和测试**

```cpp
MacAddr srcMac = stringToMac("AA:BB:CC:00:00:01");
EthernetHeader hdr;
hdr.dstMac    = BROADCAST_MAC;
hdr.srcMac    = srcMac;
hdr.etherType = static_cast<uint16_t>(EtherType::ARP);

printEthernetFrame(hdr, "（ARP请求内容）");
```

### 检查点
- [ ] MAC 地址字符串和二进制互相转换正确
- [ ] `isBroadcast` 判断正确
- [ ] 打印格式清晰，能区分广播帧和单播帧

---

## 实验二：ARP 报文结构

### 目标
定义 ARP 报文结构，区分 ARP 请求和 ARP 应答，实现报文的构造和解析。

### 背景知识：ARP 报文格式

ARP（地址解析协议）用于"已知 IP → 查询 MAC"。

```
+--------+--------+--------+--------+
| 硬件类型(2) | 协议类型(2) |
+--------+--------+--------+--------+
| 硬件地址长度(1)| 协议地址长度(1)| 操作码(2) |
+--------+--------+--------+--------+
|        发送方 MAC 地址（6字节）       |
+--------+--------+--------+--------+
|        发送方 IP 地址（4字节）        |
+--------+--------+--------+--------+
|        目标 MAC 地址（6字节）         |
+--------+--------+--------+--------+
|        目标 IP 地址（4字节）          |
+--------+--------+--------+--------+
```

| 字段 | 值 | 含义 |
|------|------|------|
| 硬件类型 | 0x0001 | 以太网 |
| 协议类型 | 0x0800 | IPv4 |
| 硬件地址长度 | 6 | MAC 地址 6 字节 |
| 协议地址长度 | 4 | IP 地址 4 字节 |
| 操作码 | 1=请求，2=应答 | 区分 ARP 请求和 ARP 应答 |

**ARP 请求：** 目标 MAC 填 00:00:00:00:00:00（未知）。以太网帧目的 MAC 填 FF:FF:FF:FF:FF:FF（广播）。

**ARP 应答：** 目标 MAC 填上请求方 MAC，以太网帧目的 MAC 填请求方 MAC（单播）。

### 步骤

**在 `datalink.h/cpp` 中新增：**

```cpp
struct ArpPacket {
    uint16_t hwType   = 0x0001;   // 硬件类型：以太网
    uint16_t protoType= 0x0800;   // 协议类型：IPv4
    uint8_t  hwLen    = 6;        // MAC 地址长度
    uint8_t  protoLen = 4;        // IP 地址长度
    uint16_t opCode;              // 1=请求, 2=应答
    MacAddr  senderMac;
    uint32_t senderIP;
    MacAddr  targetMac;
    uint32_t targetIP;
};

// 构造 ARP 请求报文
ArpPacket makeArpRequest(const MacAddr& senderMac, uint32_t senderIP, uint32_t targetIP);

// 构造 ARP 应答报文
ArpPacket makeArpReply(const ArpPacket& request, const MacAddr& replyMac);

// 打印 ARP 报文
void printArpPacket(const ArpPacket& pkt);
```

**测试：**
```cpp
uint32_t senderIP = stringToIP("192.168.1.100");
uint32_t targetIP = stringToIP("192.168.1.1");
MacAddr  senderMac = stringToMac("AA:BB:CC:00:00:01");

ArpPacket req = makeArpRequest(senderMac, senderIP, targetIP);
printArpPacket(req);
// 应该输出：who has 192.168.1.1? Tell 192.168.1.100
```

### 检查点
- [ ] ARP 请求报文构造正确（目标 MAC 全0）
- [ ] ARP 应答报文构造正确（目标 MAC 填上请求方 MAC）
- [ ] 能理解 ARP 请求为什么用广播，ARP 应答为什么可以用单播

---

## 实验三：ARP 协议完整流程模拟

### 目标
模拟局域网内两台主机通信前的 ARP 交互全过程，包括 ARP 缓存的建立和使用。

### 背景知识：ARP 工作流程

```
主机A (192.168.1.100, MAC=AA:BB:CC:00:00:01)
主机B (192.168.1.200, MAC=DD:EE:FF:00:00:02)

场景：A 想发数据给 B，但 A 不知道 B 的 MAC 地址

步骤1：A 检查 ARP 缓存
  → 没有 192.168.1.200 的记录

步骤2：A 广播 ARP 请求
  → 以太帧 src=AA:BB:CC:00:00:01, dst=FF:FF:FF:FF:FF:FF
  → ARP请求：who has 192.168.1.200? Tell 192.168.1.100

步骤3：局域网内所有主机收到广播
  → 主机B 发现是问自己，回复 ARP 应答（单播）
  → 以太帧 src=DD:EE:FF:00:00:02, dst=AA:BB:CC:00:00:01
  → ARP应答：192.168.1.200 is at DD:EE:FF:00:00:02

步骤4：A 收到应答，更新 ARP 缓存
  → ARP缓存：192.168.1.200 → DD:EE:FF:00:00:02

步骤5：A 现在可以直接发以太帧给 B
  → 以太帧 src=AA:BB:CC:00:00:01, dst=DD:EE:FF:00:00:02（直接）
```

### 步骤

**在 `datalink.h/cpp` 中实现 ARP 缓存和模拟：**

```cpp
#include <map>
#include <optional>

class ArpCache {
public:
    void add(uint32_t ip, const MacAddr& mac);
    std::optional<MacAddr> lookup(uint32_t ip) const;
    void print() const;
    
private:
    std::map<uint32_t, MacAddr> cache;
};

// 模拟完整 ARP 流程
void simulateArpFlow(
    const std::string& hostAIP, const std::string& hostAMac,
    const std::string& hostBIP, const std::string& hostBMac
);
```

**`simulateArpFlow` 实现：**

```
1. 初始化：
   ArpCache cacheA（主机A的缓存，初始为空）
   
2. 主机A 发送数据前，先查 ARP 缓存：
   log: "[链路层] 主机A 查找 ARP 缓存，目标 IP: hostBIP → 未命中"

3. 构造并发送 ARP 请求：
   req = makeArpRequest(hostAMac, hostAIP, hostBIP)
   log: "[链路层] 主机A 广播 ARP 请求"
   printArpPacket(req)
   printEthernetFrame(广播帧头, "ARP请求")

4. 主机B 处理请求：
   log: "[链路层] 主机B 收到 ARP 请求，目标IP匹配自己，回复"
   reply = makeArpReply(req, hostBMac)
   log: "[链路层] 主机B 单播 ARP 应答"
   printArpPacket(reply)

5. 主机A 处理应答：
   cacheA.add(hostBIP, hostBMac)
   log: "[链路层] 主机A 更新 ARP 缓存"
   cacheA.print()

6. 主机A 第二次发数据，再查 ARP 缓存：
   log: "[链路层] 主机A 查找 ARP 缓存 → 命中！MAC=hostBMac"
   log: "[链路层] 主机A 直接发以太帧，无需再发 ARP 请求"
   printEthernetFrame(单播帧头, "HTTP数据")
```

### 检查点
- [ ] ARP 流程完整模拟，第一次发现 ARP 请求，第二次直接用缓存
- [ ] 理解"ARP 广播 → 单播应答"的非对称设计原因
- [ ] 理解为什么局域网通信用 MAC 地址而不是 IP 地址

---

## 实验四：交换机转发表自学习

### 目标
模拟交换机的 MAC 地址表自学习过程，理解交换机如何从"广播"进化到"精确转发"。

### 背景知识：交换机工作原理

**交换机 vs 集线器（Hub）：**
- 集线器：收到帧后无条件从所有端口转发（广播风暴）
- 交换机：维护 MAC 地址表，只从对应端口转发（精确转发）

**MAC 地址表的自学习过程：**
```
初始状态：MAC 地址表为空

步骤1：主机A (port 1, MAC=AA) 发帧给主机B (MAC=BB)
  → 交换机从 port1 收到帧
  → 学习：AA 在 port1（记录到 MAC 表）
  → 查 MAC 表：BB 未知 → 向所有其他端口广播（除 port1 外）

步骤2：主机B (port 2, MAC=BB) 收到帧，回复主机A
  → 交换机从 port2 收到帧
  → 学习：BB 在 port2（记录到 MAC 表）
  → 查 MAC 表：AA 在 port1 → 只从 port1 转发（精确转发）

步骤3：此后 A↔B 通信，都精确转发，不再广播
```

### 步骤

**在 `datalink.h/cpp` 中实现交换机：**

```cpp
class Switch {
public:
    Switch(int numPorts);
    
    // 处理一个帧（src=源MAC，dst=目的MAC，fromPort=收到帧的端口）
    // 返回转发的端口列表（-1 表示广播）
    std::vector<int> forward(const MacAddr& src, const MacAddr& dst, int fromPort);
    
    void printMacTable() const;
    
private:
    int numPorts;
    std::map<MacAddr, int> macTable;   // MAC地址 → 端口号
};
```

**`forward` 实现逻辑：**
```
1. 学习：将 src → fromPort 记录到 macTable（如果已有相同记录则跳过打印）
   log: "[链路层] 交换机学习：MAC=src 在 port fromPort"

2. 查找目的 MAC：
   if dst == BROADCAST_MAC:
     log: "[链路层] 广播帧，泛洪到所有端口（除 fromPort）"
     return {所有端口除 fromPort}
   
   auto it = macTable.find(dst)
   if it == macTable.end():
     log: "[链路层] 未知目的MAC，泛洪"
     return {所有端口除 fromPort}
   else:
     log: "[链路层] 精确转发：MAC=dst 在 port it->second"
     return {it->second}
```

**演示场景（4台主机连接到4端口交换机）：**

```cpp
Switch sw(4);
MacAddr macA = stringToMac("AA:00:00:00:00:01");
MacAddr macB = stringToMac("BB:00:00:00:00:02");
MacAddr macC = stringToMac("CC:00:00:00:00:03");
MacAddr macD = stringToMac("DD:00:00:00:00:04");

std::cout << "=== A 发帧给 B（B的MAC未知）===" << std::endl;
sw.forward(macA, macB, 1);   // A在port1，不知道B在哪
sw.printMacTable();

std::cout << "\n=== B 回复 A ===" << std::endl;
sw.forward(macB, macA, 2);   // B在port2，此时A的MAC已知
sw.printMacTable();

std::cout << "\n=== C 发帧给 A ===" << std::endl;
sw.forward(macC, macA, 3);   // C在port3，A的MAC已知，精确转发
sw.printMacTable();

std::cout << "\n=== A 再次发帧给 B ===" << std::endl;
sw.forward(macA, macB, 1);   // B的MAC现在已知，精确转发
```

**终端输出示例：**
```
[链路层] === A 发帧给 B（B的MAC未知）===
[链路层]   学习：AA:00:00:00:00:01 在 port 1
[链路层]   目的MAC BB:00:00:00:00:02 未知，泛洪 → port 2,3,4

[链路层] === B 回复 A ===
[链路层]   学习：BB:00:00:00:00:02 在 port 2
[链路层]   精确转发：AA:00:00:00:00:01 → port 1

[链路层] === C 发帧给 A ===
[链路层]   学习：CC:00:00:00:00:03 在 port 3
[链路层]   精确转发：AA:00:00:00:00:01 → port 1

[链路层] === A 再次发帧给 B ===
[链路层]   AA:00:00:00:00:01 已在 port 1（无需更新）
[链路层]   精确转发：BB:00:00:00:00:02 → port 2
```

### 检查点
- [ ] 前两次通信有泛洪，之后变为精确转发
- [ ] MAC 地址表随着通信逐步学习完整
- [ ] 理解交换机和路由器的本质区别（二层 vs 三层）

---

## 实验五：完整的"IP→MAC→帧"封装流程串联

### 目标
把第三、四阶段的知识串联：模拟一个完整的数据包从网络层到数据链路层的封装过程。

### 步骤

**在 `main.cpp` 中实现完整封装演示：**

```
场景：主机A (192.168.1.100, MAC=AA:BB:CC:00:00:01) 
     向  主机B (192.168.1.200, MAC=DD:EE:FF:00:00:02) 
     发一个 HTTP 请求

1. [应用层] 准备 HTTP 请求数据
   log: "[应用层] GET /index.html HTTP/1.1"

2. [传输层] 封装为 TCP 报文段
   log: "[传输层]   TCP  src=54321  dst=80  seq=1000"

3. [网络层] 封装为 IP 数据报
   IPv4Header 填写 src/dst IP，TTL=64，Protocol=TCP
   log: "[网络层]     IP   src=192.168.1.100  dst=192.168.1.200  TTL=64"

4. [链路层] 检查 ARP 缓存，获取目的 MAC
   若缓存命中，直接封装以太网帧
   EthernetHeader 填写 src/dst MAC
   log: "[链路层]       以太帧  src=AA:BB:CC:00:00:01  dst=DD:EE:FF:00:00:02"

5. [物理层] 转为比特流（第七阶段实现，这里先打占位日志）
   log: "[物理层]         比特流: 0100... (共N比特)"
```

用 `Packet` 结构体记录每层封装的内容，最后调用 `packet.printEncapsulation()` 打印完整封装过程。

### 检查点
- [ ] 完整的七层封装日志能正确打印
- [ ] 能清楚说出数据在每一层被"加了什么头部"
- [ ] 理解为什么是"封装"而不是"复制"（下层把上层整体当作数据来处理）

---

## 阶段总结

完成本阶段后，新增的内容：

| 文件 | 内容 |
|------|------|
| `src/layers/datalink.h/cpp` | 以太网帧结构，ARP 报文，ARP 缓存，交换机转发表自学习 |

**你现在能回答：**
- MAC 地址和 IP 地址的本质区别是什么？
- ARP 请求为什么用广播，应答为什么用单播？
- ARP 缓存的作用是什么？如果缓存条目过期了会怎样？
- 交换机是如何学习 MAC 地址表的？
- 交换机和路由器的本质区别（工作在哪层，依据什么转发）？
- 以太网帧的 `EtherType` 字段有什么用？

---

## 进入第五阶段的前提

满足以下条件后，再看第五阶段手册：

- [ ] ARP 完整流程模拟能正确运行（广播请求→单播应答→缓存更新）
- [ ] 交换机转发表自学习演示能正确运行
- [ ] 完整七层封装的串联演示已实现（即使物理层是占位符）
- [ ] 理解从应用层到链路层，每层各"加了什么头部"

---

## 常见问题

**Q：局域网内两台主机通信，用的是 IP 地址还是 MAC 地址？**  
A：两个都用，但在不同层上。IP 地址用于网络层寻址（确认目标在哪个网络），MAC 地址用于数据链路层实际传输（确认局域网内目标的具体位置）。`ping 192.168.1.200` 时，系统先查 ARP 缓存找到对应 MAC，然后才能发以太帧。

**Q：ARP 是不是只在同一局域网内有效？**  
A：是的。ARP 广播不会跨越路由器（路由器不转发广播帧）。跨网段通信时，主机发 ARP 请求的对象是自己的**默认网关**（路由器），而不是目标主机。路由器有自己的 ARP 缓存和路由表，负责在不同网段之间转发。

**Q：ARP 欺骗是什么？**  
A：攻击者发送虚假的 ARP 应答，把自己的 MAC 地址绑定到某个 IP（比如网关的 IP）。其他主机更新 ARP 缓存后，发往网关的流量就会被发到攻击者的机器，形成中间人攻击。这是局域网安全的经典攻击方式，防御方法是静态 ARP 绑定或使用 ARP 检测工具。

**Q：MAC 地址表中的条目会过期吗？**  
A：真实的交换机中，MAC 地址表条目有老化时间（默认 300 秒），超时未更新则删除，防止表过大和错误条目长期存在。本 Demo 的模拟版本可以暂时不实现老化，重点理解自学习机制。
