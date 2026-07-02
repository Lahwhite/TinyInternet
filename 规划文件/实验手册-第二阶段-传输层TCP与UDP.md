# 实验手册 · 第二阶段：传输层 —— TCP 与 UDP

> **阶段目标：** 用 C++ struct 手工定义 TCP / UDP 报文头，实现 TCP 三次握手 / 四次挥手的状态机模拟，并在 UDP 之上手动实现可靠传输（Stop-and-Wait ARQ）。  
> **预计时间：** 2周，每天约1小时  
> **前置条件：** 第一阶段全部完成，HTTP 服务器能正常运行

---

## 本阶段涉及的文件变动

```
internet/
└── src/
    ├── main.cpp                    ← 更新：增加传输层演示入口
    ├── layers/
    │   ├── application.h/cpp       ← 无需修改
    │   └── transport.h/cpp         ← 本阶段新建
    ├── demos/
    │   └── tcp_handshake.h/cpp     ← 本阶段新建
    └── utils/
        ├── logger.h                ← 无需修改
        └── packet.h/cpp            ← 本阶段新建（报文封装工具）
```

**本阶段不涉及：** `network.h` / `datalink.h` / `physical.h`，这些留给后续阶段。

---

## 背景知识：传输层做什么

应用层只管"我要发这些数据"，传输层负责解决：
- **如何切分数据**（大数据切成多个报文段）
- **如何保证送达**（确认、重传）
- **如何控制流量**（防止发太快把接收方撑爆）
- **如何控制拥塞**（防止把网络本身撑爆）

传输层有两个核心协议：**TCP**（可靠、有序、面向连接）和 **UDP**（不可靠、无序、无连接）。

---

## 实验一：定义报文结构，理解字段含义

### 目标
用 C++ `struct` 手工定义 TCP 和 UDP 的报文头结构，理解每个字段的含义。

### 背景知识：TCP 报文段结构

```
 0                   1                   2                   3
 0 1 2 3 4 5 6 7 8 9 0 1 2 3 4 5 6 7 8 9 0 1 2 3 4 5 6 7 8 9 0 1
+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+
|          Source Port          |       Destination Port        |
+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+
|                        Sequence Number                        |
+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+
|                    Acknowledgment Number                      |
+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+
|  Data |           |U|A|P|R|S|F|                               |
| Offset| Reserved  |R|C|S|S|Y|I|            Window            |
|       |           |G|K|H|T|N|N|                               |
+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+
|           Checksum            |         Urgent Pointer        |
+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+
```

各字段含义：

| 字段 | 长度 | 含义 |
|------|------|------|
| Source Port | 16位 | 发送方端口 |
| Destination Port | 16位 | 接收方端口 |
| Sequence Number | 32位 | 本报文段第一个字节的序号（初始值随机，三次握手时使用） |
| Acknowledgment Number | 32位 | 期望收到的下一个字节的序号（ACK=1 时有效） |
| Data Offset | 4位 | TCP 头部长度（单位：4字节，最小值5，即20字节） |
| 标志位 URG/ACK/PSH/RST/SYN/FIN | 各1位 | 控制位，决定报文类型 |
| Window | 16位 | 接收窗口大小（流量控制用） |
| Checksum | 16位 | 校验和（含伪首部） |

### 步骤

**1. 新建 `src/layers/transport.h`**

定义 TCP 报文头、UDP 报文头和标志位枚举：

```cpp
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
```

**2. 新建 `src/utils/packet.h`**

定义通用报文封装结构，用于在各层之间传递数据：

```cpp
#pragma once
#include <string>
#include <vector>

struct Packet {
    std::string payload;   // 数据载荷（上层传下来的内容）
    
    // 各层添加的头部信息（用字符串描述，便于日志打印）
    std::string appHeader;
    std::string transportHeader;
    std::string networkHeader;
    std::string datalinkHeader;
    std::string physicalBits;
    
    // 打印当前封装状态
    void printEncapsulation() const;
};
```

**3. 新建 `src/utils/packet.cpp`**

实现 `printEncapsulation()`：逐层打印，已有的头部显示内容，未封装的层显示"（未封装）"。

**4. 更新 `CMakeLists.txt`**

添加 `src/layers/transport.cpp`（后续有实现时用）和 `src/utils/packet.cpp`。

### 检查点
- [ ] 编译通过
- [ ] 理解 TCP 报文头每个字段的含义（能在纸上默写结构图）
- [ ] 理解 TCP 和 UDP 报文头大小的差异（TCP 20字节，UDP 8字节）

---

## 实验二：TCP 三次握手状态机

### 目标
用 C++ 枚举类实现 TCP 连接状态机，模拟三次握手的完整过程，在终端打印每一步的状态转移和报文内容。

### 背景知识：三次握手

```
客户端                          服务端
  |                               |
  |--- SYN (seq=x) -------------->|   客户端：CLOSED → SYN_SENT
  |                               |   服务端：LISTEN → SYN_RECEIVED
  |<-- SYN+ACK (seq=y, ack=x+1) --|
  |                               |
  |--- ACK (ack=y+1) ------------>|   客户端：SYN_SENT → ESTABLISHED
                                      服务端：SYN_RECEIVED → ESTABLISHED
```

**为什么是三次，不是两次？**
- 两次握手：服务端无法确认"客户端能收到服务端的消息"
- 三次握手：双方都能确认"对方能收我的消息，我也能收对方的消息"

**序号的作用：**
- `seq=x`：本次发送的起始字节序号，随机初始化（ISN，Initial Sequence Number）
- `ack=x+1`：期望收到对方的下一个字节序号（确认已收到 x 之前的所有数据）

### 步骤

**1. 新建 `src/demos/tcp_handshake.h`**

定义 TCP 连接状态和演示函数：

```cpp
#pragma once

// TCP 连接状态（RFC 793 定义的状态机）
enum class TcpState {
    CLOSED,
    LISTEN,
    SYN_SENT,
    SYN_RECEIVED,
    ESTABLISHED,
    FIN_WAIT_1,
    FIN_WAIT_2,
    CLOSE_WAIT,
    LAST_ACK,
    TIME_WAIT
};

std::string tcpStateToString(TcpState state);

// 演示三次握手
void demoThreeWayHandshake();

// 演示四次挥手
void demoFourWayWave();
```

**2. 新建 `src/demos/tcp_handshake.cpp`**

实现 `demoThreeWayHandshake()`：

```
模拟两个端点：client 和 server，各有一个 TcpState。

步骤1：
  server 进入 LISTEN 状态
  打印：[服务端] 状态: CLOSED → LISTEN

步骤2（第一次握手）：
  client 生成随机初始序号 clientISN（用 rand()）
  client 发送 SYN 报文（flags = SYN，seq = clientISN）
  client 状态：CLOSED → SYN_SENT
  打印报文内容：[客户端→服务端] SYN  seq=clientISN

步骤3（第二次握手）：
  server 收到 SYN
  server 生成随机初始序号 serverISN
  server 发送 SYN+ACK 报文（flags = SYN|ACK，seq = serverISN，ack = clientISN+1）
  server 状态：LISTEN → SYN_RECEIVED
  打印报文内容：[服务端→客户端] SYN+ACK  seq=serverISN  ack=clientISN+1

步骤4（第三次握手）：
  client 收到 SYN+ACK，验证 ack == clientISN+1（模拟验证）
  client 发送 ACK 报文（flags = ACK，ack = serverISN+1）
  client 状态：SYN_SENT → ESTABLISHED
  打印报文内容：[客户端→服务端] ACK  ack=serverISN+1

步骤5：
  server 收到 ACK
  server 状态：SYN_RECEIVED → ESTABLISHED
  打印：[服务端] 状态: SYN_RECEIVED → ESTABLISHED

打印：连接建立完成！
```

**3. 实现 `demoFourWayWave()`**

四次挥手流程（假设客户端主动关闭）：

```
[客户端→服务端] FIN  seq=m              客户端：ESTABLISHED → FIN_WAIT_1
[服务端→客户端] ACK  ack=m+1            服务端：ESTABLISHED → CLOSE_WAIT
                                        客户端：FIN_WAIT_1 → FIN_WAIT_2
[服务端→客户端] FIN  seq=n              服务端：CLOSE_WAIT → LAST_ACK
[客户端→服务端] ACK  ack=n+1            客户端：FIN_WAIT_2 → TIME_WAIT
                                        服务端：LAST_ACK → CLOSED
（客户端等待 2MSL 后）                   客户端：TIME_WAIT → CLOSED
```

> **为什么需要 TIME_WAIT？**  
> 客户端发出最后一个 ACK 后，如果这个 ACK 丢了，服务端会重发 FIN。客户端需要等待 2MSL（最大报文生存时间×2）以便能收到并回复重传的 FIN。如果立即关闭，下次用同一个端口建立的新连接可能收到上一次连接的延迟 ACK，造成混乱。

**4. 更新 `CMakeLists.txt` 和 `main.cpp`**

添加 `src/demos/tcp_handshake.cpp`，在 `main.cpp` 中调用：
```cpp
demoThreeWayHandshake();
std::cout << "\n--- 开始四次挥手 ---\n";
demoFourWayWave();
```

### 检查点
- [ ] 终端打印出完整的三次握手过程，序号正确
- [ ] 终端打印出完整的四次挥手过程，状态转移正确
- [ ] 能回答：为什么握手是三次不是两次？TIME_WAIT 状态存在的意义？

---

## 实验三：滑动窗口模拟

### 目标
模拟 TCP 的滑动窗口机制，演示发送方如何根据接收方的窗口大小控制发送速率。

### 背景知识：滑动窗口

假设接收方窗口（rwnd）= 4（允许同时有4个未确认的报文段在途）：

```
发送缓冲区：[1][2][3][4][5][6][7][8][9][10]
                ↑           ↑
             已发未确认      窗口右边界

发送窗口 = min(rwnd, cwnd)  （cwnd 是拥塞窗口，见下一个知识点）
```

发送方维护三个指针：
- `SND.UNA`：已发送但未确认的最小序号
- `SND.NXT`：下一个要发送的序号  
- `SND.UNA + rwnd`：窗口右边界，超过这个不能发

### 步骤

**在 `transport.cpp` 中实现 `simulateSlidingWindow()` 函数：**

```
参数：totalPackets（总报文数），windowSize（窗口大小）

模拟过程：
- 维护 sent（已发送未确认），confirmed（已确认）
- 每轮循环：
  1. 计算当前可发送数量 = windowSize - (sent - confirmed)
  2. 发送相应数量的报文（打印发送日志）
  3. 模拟网络延迟（sleep 一小段时间）
  4. 假设全部收到 ACK，移动确认窗口
  5. 打印当前窗口状态：[已确认|发送中|可发送|待发送]

可以模拟一个丢包场景：
  第3轮丢失报文5（不移动确认窗口），触发快重传
```

**终端输出示例：**
```
[传输层] 窗口大小=4，总报文=10
[传输层]   发送 [1][2][3][4]
[传输层]   收到 ACK 1,2,3,4  窗口滑动 →
[传输层]   发送 [5][6][7][8]
[传输层]   报文5丢失！收到3个重复ACK(4)
[传输层]   快重传：重发 [5]
[传输层]   收到 ACK 5,6,7,8  窗口继续滑动 →
[传输层]   发送 [9][10]
[传输层] 传输完成
```

### 检查点
- [ ] 滑动窗口模拟能正常运行
- [ ] 理解 SND.UNA / SND.NXT / 窗口右边界的含义
- [ ] 理解快重传：收到 3 个重复 ACK 后立即重传丢失的报文

---

## 实验四：拥塞控制四个阶段

### 目标
模拟 TCP 拥塞控制的四个阶段：慢启动、拥塞避免、快重传、快恢复，打印每轮 cwnd（拥塞窗口）的变化。

### 背景知识

TCP 用 cwnd（拥塞窗口）来控制发送速率，防止把网络打满：

| 阶段 | 触发条件 | cwnd 变化规则 |
|------|---------|-------------|
| 慢启动 | 初始或超时重传后 | 每收到一个 ACK，cwnd += 1（指数增长） |
| 拥塞避免 | cwnd >= ssthresh（慢启动阈值）时 | 每轮 cwnd += 1（线性增长） |
| 快重传 | 收到 3 个重复 ACK | 立即重传丢失报文，不等超时 |
| 快恢复 | 快重传后 | ssthresh = cwnd/2，cwnd = ssthresh（不降到1）|

超时重传（更严重的拥塞信号）：
- ssthresh = cwnd / 2
- cwnd = 1（重新从慢启动开始）

### 步骤

**在 `transport.cpp` 中实现 `simulateCongestionControl()` 函数：**

```
初始化：
  cwnd = 1
  ssthresh = 16
  round = 0

模拟若干轮：
  round++
  
  if cwnd < ssthresh:
    阶段 = 慢启动
    cwnd *= 2（每轮翻倍）
  else:
    阶段 = 拥塞避免
    cwnd += 1
  
  打印：第N轮  cwnd=X  ssthresh=Y  阶段=Z
  
  // 模拟在第8轮发生3个重复ACK（拥塞信号）
  if round == 8:
    打印：收到3个重复ACK！触发快重传+快恢复
    ssthresh = cwnd / 2
    cwnd = ssthresh
    打印：ssthresh → X/2，cwnd → ssthresh
  
  // 模拟在第12轮发生超时（更严重的拥塞）
  if round == 12:
    打印：超时！触发慢启动
    ssthresh = cwnd / 2
    cwnd = 1
```

**终端输出示例：**
```
[传输层] 拥塞控制模拟开始，ssthresh=16
[传输层]   第1轮   cwnd=2    ssthresh=16  [慢启动]
[传输层]   第2轮   cwnd=4    ssthresh=16  [慢启动]
[传输层]   第3轮   cwnd=8    ssthresh=16  [慢启动]
[传输层]   第4轮   cwnd=16   ssthresh=16  [慢启动→拥塞避免]
[传输层]   第5轮   cwnd=17   ssthresh=16  [拥塞避免]
...
[传输层]   第8轮   cwnd=20   ssthresh=16  [拥塞避免]
[传输层]   收到3个重复ACK！触发快重传+快恢复
[传输层]   ssthresh=10，cwnd=10
[传输层]   第9轮   cwnd=11   ssthresh=10  [拥塞避免]
```

### 检查点
- [ ] 拥塞控制模拟能正常运行
- [ ] 慢启动阶段 cwnd 指数增长，拥塞避免阶段线性增长
- [ ] 快重传后 cwnd 减半，超时后 cwnd 降为 1
- [ ] 能解释：为什么慢启动实际上并不"慢"？

---

## 实验五：在 UDP 上实现可靠传输（Stop-and-Wait ARQ）

### 目标
用 POSIX `SOCK_DGRAM` 套接字发送 UDP 报文，在应用层模拟 ACK 确认和超时重传，理解"可靠传输"的本质。

### 背景知识

UDP 本身不可靠（不保证送达、不保证顺序）。但很多协议（比如 QUIC、实时视频）选择在 UDP 之上自己实现可靠性，因为这样可以更灵活地控制重传策略（不像 TCP 那样强制一套固定的拥塞控制）。

**Stop-and-Wait ARQ（停等协议）：**
- 发送方发一个包，等待 ACK
- 收到 ACK 后再发下一个包
- 超时未收到 ACK：重传

这是最简单的可靠传输协议，效率低（同时只有一个包在途），但逻辑清晰，适合理解原理。

### 步骤

**1. 在 `transport.cpp` 中实现 UDP 发送端**

```
1. socket(AF_INET, SOCK_DGRAM, 0)  创建 UDP 套接字
2. 设置超时：
   struct timeval tv;
   tv.tv_sec = 1;   // 1秒超时
   tv.tv_usec = 0;
   setsockopt(sock, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof(tv));
3. 循环发送每个包：
   a. 构造报文：seqNum(4字节) + data
   b. sendto() 发送
   c. 打印：[传输层] 发送 seq=X，等待ACK...
   d. recvfrom() 等待 ACK（超时1秒）
   e. 如果超时：打印超时，重传
   f. 如果收到 ACK 且 seqNum 匹配：打印收到ACK，发下一包
```

**2. 实现 UDP 接收端**

```
1. socket + bind 到一个端口
2. 循环 recvfrom()：
   a. 收到包，解析 seqNum
   b. 模拟10%丢包（rand() % 10 == 0 时不发 ACK，模拟丢包）
   c. 否则 sendto() 发回 ACK（格式：seqNum(4字节)）
   d. 打印：[传输层] 收到 seq=X，发送 ACK
```

**3. 在 `main.cpp` 中运行演示**

可以用两个线程分别运行发送端和接收端：
```cpp
#include <thread>

std::thread receiver([]{ udpReceiver(9090); });
std::this_thread::sleep_for(std::chrono::milliseconds(100));  // 等接收端就绪
udpSender("127.0.0.1", 9090, {"Hello", "World", "NetworkDemo"});
receiver.join();
```

**终端输出示例：**
```
[传输层]   发送 seq=0  data="Hello"，等待ACK...
[传输层]   收到 ACK seq=0，继续发送
[传输层]   发送 seq=1  data="World"，等待ACK...
[传输层]   超时！重传 seq=1  data="World"
[传输层]   收到 ACK seq=1，继续发送
[传输层]   发送 seq=2  data="NetworkDemo"，等待ACK...
[传输层]   收到 ACK seq=2，传输完成
```

### 检查点
- [ ] UDP 发送和接收端能正常通信
- [ ] 模拟丢包时能正确触发超时重传
- [ ] 理解 UDP 和 TCP 在可靠性上的本质区别

---

## 阶段总结

完成本阶段后，新增的内容：

| 文件 | 内容 |
|------|------|
| `src/layers/transport.h/cpp` | TCP/UDP 报文头结构，滑动窗口模拟，拥塞控制模拟 |
| `src/demos/tcp_handshake.h/cpp` | TCP 三次握手 / 四次挥手状态机演示 |
| `src/utils/packet.h/cpp` | 通用报文封装结构 |

**你现在能回答：**
- TCP 报文头有哪些字段，各自的含义是什么？
- 三次握手的每一步发了什么报文？为什么是三次不是两次？
- 四次挥手为什么不能合并成三次（为什么不直接 FIN+ACK）？
- TIME_WAIT 状态存在的意义是什么？
- 滑动窗口中 SND.UNA 和 SND.NXT 各代表什么？
- 慢启动、拥塞避免、快重传、快恢复各在什么情况下触发？

---

## 进入第三阶段的前提

满足以下条件后，再看第三阶段手册：

- [ ] TCP 三次握手状态机能正确运行，序号逻辑正确
- [ ] 四次挥手状态机能正确运行，TIME_WAIT 状态已体现
- [ ] UDP 可靠传输能演示丢包重传
- [ ] 能解释拥塞控制四个阶段的触发条件和 cwnd 变化规则

---

## 常见问题

**Q：`SOCK_DGRAM` 套接字能调用 `connect()` 吗？**  
A：可以，但对 UDP 来说 `connect()` 只是记录目标地址，不真正建立连接，之后可以用 `send()`/`recv()` 代替 `sendto()`/`recvfrom()`。本阶段建议直接用 `sendto()`/`recvfrom()`，更清晰地体现 UDP 的无连接特性。

**Q：为什么 TCP 序号是随机初始化而不是从 0 开始？**  
A：如果从 0 开始，当旧的网络连接的延迟报文（序号 0、1、2...）到达时，新建立的同端口连接可能误认为这是自己的数据（因为序号匹配）。随机 ISN 大大降低了这种"报文幽灵"出现的概率。

**Q：快重传后 cwnd = ssthresh，而不是 cwnd = 1，这是为什么？**  
A：超时重传说明网络已经严重拥塞（报文直接丢了），所以要从头慢启动（cwnd=1）。而收到3个重复ACK说明网络只是有轻微拥塞（后续报文还在到达，说明网络没有完全断），所以不需要降到最低，只需减半（快恢复）。

**Q：`recv()` 设置超时后，如果超时会怎样？**  
A：`recv()` 返回 -1，`errno` 被设置为 `EAGAIN` 或 `EWOULDBLOCK`。判断方法：
```cpp
if (n < 0 && (errno == EAGAIN || errno == EWOULDBLOCK)) {
    // 超时
}
```
