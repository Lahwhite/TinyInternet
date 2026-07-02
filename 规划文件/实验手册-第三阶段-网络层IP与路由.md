# 实验手册 · 第三阶段：网络层 —— IP 与路由

> **阶段目标：** 手工构造 IPv4 报文结构，实现 IP 地址 / 子网掩码计算工具，用 Dijkstra 算法模拟路由器转发路径，实现 ICMP Ping / Traceroute 演示。  
> **预计时间：** 2周，每天约1小时  
> **前置条件：** 第二阶段全部完成，TCP 状态机和 UDP 可靠传输已能运行

---

## 本阶段涉及的文件变动

```
internet/
└── src/
    ├── main.cpp                    ← 更新：增加网络层演示入口
    ├── layers/
    │   ├── transport.h/cpp         ← 无需修改
    │   └── network.h/cpp           ← 本阶段新建
    └── demos/
        ├── tcp_handshake.h/cpp     ← 无需修改
        └── routing.h/cpp           ← 本阶段新建（Dijkstra 路由）
```

---

## 背景知识：网络层做什么

传输层只关心"端口到端口"的通信，但它不知道数据包要经过哪些路由器才能到达目的地。

网络层解决：
- **寻址**：IP 地址标识网络中的每一台主机
- **路由**：数据包如何从源头经过多个路由器到达目的地
- **分片与重组**：如果数据包太大（超过链路 MTU），需要拆分

---

## 实验一：IPv4 报文结构与字段解析

### 目标
用 C++ `struct` 定义 IPv4 报文头，理解每个字段的含义，实现一个"报文解析器"。

### 背景知识：IPv4 报文头结构

```
 0                   1                   2                   3
 0 1 2 3 4 5 6 7 8 9 0 1 2 3 4 5 6 7 8 9 0 1 2 3 4 5 6 7 8 9 0 1
+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+
|Version|  IHL  |Type of Service|          Total Length         |
+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+
|         Identification        |Flags|      Fragment Offset    |
+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+
|  Time to Live |    Protocol   |         Header Checksum       |
+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+
|                       Source Address                          |
+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+
|                    Destination Address                        |
+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+
```

各字段含义：

| 字段 | 长度 | 含义 |
|------|------|------|
| Version | 4位 | IP版本号，IPv4=4 |
| IHL | 4位 | 头部长度（单位：4字节，最小值5=20字节） |
| Type of Service | 8位 | 服务类型（优先级/延迟/吞吐量等，现在主要用 DSCP） |
| Total Length | 16位 | 整个 IP 数据报的总长度（头+数据） |
| Identification | 16位 | 分片标识（同一个原始包的所有分片有相同 ID） |
| Flags | 3位 | 分片控制：DF(不分片) / MF(还有更多分片) |
| Fragment Offset | 13位 | 分片偏移（单位：8字节） |
| TTL | 8位 | 生存时间，每经过一个路由器减1，为0时丢弃 |
| Protocol | 8位 | 上层协议（TCP=6，UDP=17，ICMP=1） |
| Header Checksum | 16位 | 仅校验头部（不含数据）的校验和 |
| Source Address | 32位 | 源 IP 地址 |
| Destination Address | 32位 | 目的 IP 地址 |

### 步骤

**1. 新建 `src/layers/network.h`**

```cpp
#pragma once
#include <cstdint>
#include <string>

// IPv4 报文头（20字节，不含选项）
struct IPv4Header {
    uint8_t  versionIHL;      // 版本(高4位) + 头部长度(低4位)
    uint8_t  tos;             // 服务类型
    uint16_t totalLength;     // 总长度
    uint16_t identification;  // 分片标识
    uint16_t flagsOffset;     // 标志位(高3位) + 分片偏移(低13位)
    uint8_t  ttl;             // 生存时间
    uint8_t  protocol;        // 上层协议
    uint16_t checksum;        // 头部校验和
    uint32_t srcIP;           // 源 IP（32位无符号整数形式）
    uint32_t dstIP;           // 目的 IP
};

// 上层协议号
enum class IPProtocol : uint8_t {
    ICMP = 1,
    TCP  = 6,
    UDP  = 17
};

// IP 地址工具函数
std::string ipToString(uint32_t ip);         // 32位→"192.168.1.1"
uint32_t    stringToIP(const std::string& s); // "192.168.1.1"→32位

// 打印 IPv4 报文头（调试用）
void printIPv4Header(const IPv4Header& hdr);
```

**2. 新建 `src/layers/network.cpp`**

实现 `ipToString`：
```
uint32_t ip 存储的是网络字节序（大端）
需要把4个字节分别提取出来，用 "." 连接
提示：
  b3 = (ip >> 24) & 0xFF
  b2 = (ip >> 16) & 0xFF
  b1 = (ip >>  8) & 0xFF
  b0 = ip & 0xFF
  返回 b3 + "." + b2 + "." + b1 + "." + b0
```

实现 `stringToIP`：
```
用 sscanf(s.c_str(), "%d.%d.%d.%d", &b3, &b2, &b1, &b0)
返回 (b3 << 24) | (b2 << 16) | (b1 << 8) | b0
```

**3. 在 `main.cpp` 中测试报文构造**

```cpp
IPv4Header hdr;
hdr.versionIHL  = 0x45;   // Version=4, IHL=5
hdr.ttl         = 64;
hdr.protocol    = static_cast<uint8_t>(IPProtocol::TCP);
hdr.srcIP       = stringToIP("192.168.1.2");
hdr.dstIP       = stringToIP("93.184.216.34");
hdr.totalLength = htons(60);   // 20字节头 + 40字节数据

printIPv4Header(hdr);
```

### 检查点
- [ ] `ipToString` 和 `stringToIP` 能正确互相转换
- [ ] `printIPv4Header` 能打印出可读的报文信息
- [ ] 理解 TTL 字段的作用（为什么要有它？）

---

## 实验二：IP 地址、子网掩码与 CIDR 计算

### 目标
实现一个 IP 工具库，能计算子网地址、广播地址、主机范围、判断两个 IP 是否在同一子网。

### 背景知识：子网掩码与 CIDR

**子网掩码（Subnet Mask）：** 区分 IP 地址中"网络部分"和"主机部分"。

```
IP:           192.168.1.100   = 11000000.10101000.00000001.01100100
子网掩码:     255.255.255.0   = 11111111.11111111.11111111.00000000
                                         ↑ 1的部分=网络位，0的部分=主机位
网络地址:     192.168.1.0     = IP & 掩码（主机位全0）
广播地址:     192.168.1.255   = IP | ~掩码（主机位全1）
主机数:       256 - 2 = 254   （减去网络地址和广播地址）
```

**CIDR（无类域间路由）：** 用 `/前缀长度` 简写子网掩码。
```
192.168.1.0/24  表示前24位是网络位，等价于子网掩码 255.255.255.0
10.0.0.0/8      表示前8位是网络位，等价于子网掩码 255.0.0.0
```

### 步骤

**在 `network.h/cpp` 中新增以下工具函数：**

```cpp
// 根据前缀长度生成掩码
// 例：prefixLen=24 → 0xFFFFFF00
uint32_t prefixToMask(int prefixLen);

// 获取网络地址（IP & mask）
uint32_t getNetworkAddr(uint32_t ip, uint32_t mask);

// 获取广播地址（IP | ~mask）
uint32_t getBroadcastAddr(uint32_t ip, uint32_t mask);

// 判断两个 IP 是否在同一子网
bool isSameSubnet(uint32_t ip1, uint32_t ip2, uint32_t mask);

// 打印子网信息（IP、掩码、网络地址、广播地址、可用主机数）
void printSubnetInfo(const std::string& cidr);
```

**`printSubnetInfo("192.168.1.100/24")` 的输出示例：**
```
[网络层] 子网分析：192.168.1.100/24
[网络层]   IP 地址:   192.168.1.100
[网络层]   子网掩码:  255.255.255.0
[网络层]   网络地址:  192.168.1.0
[网络层]   广播地址:  192.168.1.255
[网络层]   主机范围:  192.168.1.1 ~ 192.168.1.254
[网络层]   可用主机:  254 台
```

**在 `main.cpp` 中测试：**
```cpp
printSubnetInfo("192.168.1.100/24");
printSubnetInfo("10.0.0.1/8");
printSubnetInfo("172.16.5.200/20");

// 测试是否在同一子网
uint32_t mask = prefixToMask(24);
bool same = isSameSubnet(stringToIP("192.168.1.100"),
                          stringToIP("192.168.1.200"), mask);
// 应该输出：true
```

### 检查点
- [ ] 三个 CIDR 的子网信息计算正确（用在线工具验证）
- [ ] `isSameSubnet` 判断正确
- [ ] 理解为什么主机数 = 2^(32-前缀长度) - 2

---

## 实验三：路由表与最长前缀匹配

### 目标
实现一个简单的路由表，支持添加路由条目和查询（最长前缀匹配算法）。

### 背景知识：路由表与最长前缀匹配

路由器维护一张路由表，每条记录包含：`目的网络/前缀 → 下一跳 IP`。

当数据包到来时，路由器用目的 IP 去匹配路由表，找最长（最具体）的匹配条目：

```
路由表：
10.0.0.0/8   → 网关A
10.1.0.0/16  → 网关B
10.1.2.0/24  → 网关C
0.0.0.0/0    → 默认网关D（匹配所有，最短前缀）

查询 10.1.2.5：
  匹配 10.0.0.0/8   ✓（前8位匹配）
  匹配 10.1.0.0/16  ✓（前16位匹配）
  匹配 10.1.2.0/24  ✓（前24位匹配）← 最长匹配，选这个→网关C
  匹配 0.0.0.0/0    ✓（永远匹配）
```

### 步骤

**在 `network.h/cpp` 中实现路由表：**

```cpp
struct RouteEntry {
    uint32_t network;    // 目的网络地址
    uint32_t mask;       // 子网掩码
    int      prefixLen;  // 前缀长度（用于最长前缀比较）
    std::string nextHop; // 下一跳 IP（字符串，便于打印）
    std::string iface;   // 出接口名（如 "eth0"）
};

class RoutingTable {
public:
    void addRoute(const std::string& cidr, const std::string& nextHop, const std::string& iface);
    std::string lookup(const std::string& dstIP) const;  // 返回下一跳IP，找不到返回空串
    void print() const;
private:
    std::vector<RouteEntry> entries;
};
```

**`lookup` 实现思路：**
```
遍历所有路由条目：
  将 dstIP 和 entry.mask 做与运算
  如果结果 == entry.network，则匹配
  记录匹配条目中 prefixLen 最大的那条
返回最长匹配的 nextHop
```

**测试：**
```cpp
RoutingTable table;
table.addRoute("10.0.0.0/8",   "10.0.0.1",  "eth0");
table.addRoute("10.1.0.0/16",  "10.1.0.1",  "eth1");
table.addRoute("10.1.2.0/24",  "10.1.2.1",  "eth2");
table.addRoute("0.0.0.0/0",    "192.168.1.1","eth3");

table.print();

std::cout << table.lookup("10.1.2.5");   // 应该输出 10.1.2.1
std::cout << table.lookup("10.1.3.1");   // 应该输出 10.1.0.1
std::cout << table.lookup("8.8.8.8");    // 应该输出 192.168.1.1（默认路由）
```

### 检查点
- [ ] 最长前缀匹配结果正确
- [ ] 默认路由（0.0.0.0/0）在没有其他匹配时被使用
- [ ] 理解为什么叫"最长"前缀匹配（更具体 = 更长）

---

## 实验四：Dijkstra 路由算法

### 目标
新建 `routing.h/cpp`，用邻接表表示网络拓扑，用 Dijkstra 算法找出源节点到所有节点的最短路径，模拟链路状态路由协议（OSPF 的核心思想）。

### 背景知识

路由算法分两类：
- **距离向量算法**（RIP）：每个路由器只知道邻居的信息，一跳一跳地学习，收敛慢
- **链路状态算法**（OSPF）：每个路由器知道全网拓扑，用 Dijkstra 找最短路，收敛快

Dijkstra 算法：给定带权图，找从源节点到所有节点的最短路径（权重=链路开销）。

### 步骤

**1. 新建 `src/demos/routing.h`**

```cpp
#pragma once
#include <string>
#include <vector>
#include <map>

struct Link {
    std::string to;   // 目的节点名称
    int         cost; // 链路开销
};

class NetworkTopology {
public:
    void addNode(const std::string& name);
    void addLink(const std::string& from, const std::string& to, int cost);  // 无向边

    // Dijkstra：返回从 src 到所有节点的最短距离和路径
    void dijkstra(const std::string& src) const;

    void print() const;  // 打印拓扑图

private:
    std::map<std::string, std::vector<Link>> graph;
};
```

**2. 新建 `src/demos/routing.cpp`**

**Dijkstra 实现：**
```
初始化：
  dist[所有节点] = INF（无穷大）
  dist[src] = 0
  prev[所有节点] = ""（无前驱）
  优先队列（最小堆）：{cost=0, node=src}

循环：
  取出堆中 cost 最小的节点 u
  如果 cost > dist[u]：跳过（过期条目）
  
  对 u 的每个邻居 v（链路开销 w）：
    if dist[u] + w < dist[v]:
      dist[v] = dist[u] + w
      prev[v] = u
      压入堆 {dist[v], v}

结果输出：
  对每个节点，回溯 prev 数组，打印完整路径和总开销
```

**3. 构建测试拓扑并演示**

```
测试网络拓扑（模拟互联网的一小部分）：

北京 ——4—— 天津
 |           |
 3           2
 |           |
上海 ——6—— 南京 ——5—— 杭州
 |
 2
 |
广州 ——3—— 深圳
```

```cpp
NetworkTopology topo;
topo.addNode("北京"); topo.addNode("天津"); topo.addNode("上海");
topo.addNode("南京"); topo.addNode("杭州"); topo.addNode("广州");
topo.addNode("深圳");

topo.addLink("北京", "天津", 4);
topo.addLink("北京", "上海", 3);
topo.addLink("天津", "南京", 2);
topo.addLink("上海", "南京", 6);
topo.addLink("南京", "杭州", 5);
topo.addLink("上海", "广州", 2);
topo.addLink("广州", "深圳", 3);

topo.print();
topo.dijkstra("北京");
```

**终端输出示例：**
```
[网络层] Dijkstra 路由计算，源节点：北京
[网络层]   北京 → 天津:  开销=4   路径: 北京 → 天津
[网络层]   北京 → 上海:  开销=3   路径: 北京 → 上海
[网络层]   北京 → 南京:  开销=5   路径: 北京 → 天津 → 南京
[网络层]   北京 → 杭州:  开销=10  路径: 北京 → 天津 → 南京 → 杭州
[网络层]   北京 → 广州:  开销=5   路径: 北京 → 上海 → 广州
[网络层]   北京 → 深圳:  开销=8   路径: 北京 → 上海 → 广州 → 深圳
```

### 检查点
- [ ] Dijkstra 结果与手算结果一致
- [ ] 路径回溯正确（能打印完整路径，不只是距离）
- [ ] 理解链路状态算法与距离向量算法的区别

---

## 实验五：NAT 地址转换模拟

### 目标
模拟家用路由器的 NAT（Network Address Translation）工作原理：内网多台主机共用一个公网 IP 出网。

### 背景知识：NAT 的工作方式

```
内网：192.168.1.100:54321 → 发往 8.8.8.8:80

NAT 路由器（公网IP: 1.2.3.4）：
1. 收到内网报文，记录映射：
   内网: 192.168.1.100:54321
   公网: 1.2.3.4:10001（路由器分配一个公网端口）
   NAT表条目: {1.2.3.4:10001 ↔ 192.168.1.100:54321}

2. 修改报文头，替换源IP:端口：
   192.168.1.100:54321 → 1.2.3.4:10001
   
3. 发往公网

4. 收到公网回包（目的 1.2.3.4:10001）：
   查 NAT 表，找到对应的内网 192.168.1.100:54321
   替换目的IP:端口，转发给内网主机
```

### 步骤

**在 `network.h/cpp` 中实现 NAT 模拟：**

```cpp
struct NatEntry {
    std::string privateIP;
    uint16_t    privatePort;
    uint16_t    publicPort;   // 路由器分配的公网端口
    std::string publicIP;     // 路由器公网 IP
};

class NatTable {
public:
    NatTable(const std::string& publicIP);
    
    // 内网发包：查找或创建 NAT 条目，返回公网地址(IP:port)
    std::string outbound(const std::string& privateIP, uint16_t privatePort);
    
    // 公网回包：根据公网端口查找内网地址
    std::string inbound(uint16_t publicPort);
    
    void print() const;

private:
    std::string publicIP;
    uint16_t    nextPort = 10000;   // 分配公网端口从 10000 开始
    std::vector<NatEntry> entries;
};
```

**演示：**
```cpp
NatTable nat("1.2.3.4");

// 三台内网主机各自发包
nat.outbound("192.168.1.100", 54321);
nat.outbound("192.168.1.101", 12345);
nat.outbound("192.168.1.100", 54322);  // 同一主机的第二个连接

nat.print();

// 模拟收到公网回包
std::cout << nat.inbound(10000);  // 应该还原为 192.168.1.100:54321
```

**终端输出示例：**
```
[网络层] NAT 转换表（公网IP: 1.2.3.4）：
[网络层]   1.2.3.4:10000  ↔  192.168.1.100:54321
[网络层]   1.2.3.4:10001  ↔  192.168.1.101:12345
[网络层]   1.2.3.4:10002  ↔  192.168.1.100:54322
[网络层] 回包 1.2.3.4:10000 → 转发给 192.168.1.100:54321
```

### 检查点
- [ ] NAT 表能正确建立映射条目
- [ ] 回包能正确还原内网地址
- [ ] 理解为什么 NAT 之后内网主机无法被公网主动访问（端口映射方向问题）

---

## 实验六：ICMP 与 TTL 递减模拟（Traceroute 原理）

### 目标
模拟数据包经过多个路由器时 TTL 递减的过程，理解 Traceroute 的工作原理。

### 背景知识：TTL 与 ICMP

- 每个 IP 数据包都有 TTL（Time to Live）字段，初始值通常是 64 或 128。
- 每经过一个路由器，TTL 减 1。
- TTL 减为 0 时，路由器丢弃数据包，并向源地址发送 ICMP "Time Exceeded" 报文。

**Traceroute 利用这一机制：**
- 第1次：发送 TTL=1 的包，第1个路由器把它丢弃，发回 ICMP 超时，暴露自己的 IP
- 第2次：发送 TTL=2 的包，第2个路由器发回 ICMP 超时
- 依此类推，逐跳发现路径上的每个路由器

### 步骤

**在 `network.cpp` 中实现 `simulateTraceroute()` 函数：**

```
定义一条模拟路径（路由器列表）：
  path = [路由器A (192.168.1.1), 路由器B (10.0.0.1),
          路由器C (172.16.0.1), 目的主机 (8.8.8.8)]

模拟 Traceroute 过程：
  for ttl = 1 to path.size():
    模拟发送 TTL=ttl 的数据包
    
    for 每个路由器 i in path:
      ttl -= 1
      if ttl == 0:
        打印：[网络层] 跳 i: ttl=0 → 路由器(path[i]) 返回 ICMP Time Exceeded
        break
      if i == path.size()-1:
        打印：[网络层] 跳 i: 到达目的地 path[i]
        结束所有循环
```

**终端输出示例：**
```
[网络层] Traceroute 模拟，目标: 8.8.8.8
[网络层]   TTL=1  →  [路由器A 192.168.1.1]  ICMP Time Exceeded
[网络层]   TTL=2  →  [路由器B 10.0.0.1]     ICMP Time Exceeded
[网络层]   TTL=3  →  [路由器C 172.16.0.1]   ICMP Time Exceeded
[网络层]   TTL=4  →  [目的主机 8.8.8.8]     到达！
```

### 检查点
- [ ] Traceroute 模拟能正确打印每一跳的路由器 IP
- [ ] 理解 TTL 字段的设计目的（防止数据包在网络中无限循环）
- [ ] 理解为什么 Traceroute 要用递增的 TTL 值来逐跳探测

---

## 阶段总结

完成本阶段后，新增的内容：

| 文件 | 内容 |
|------|------|
| `src/layers/network.h/cpp` | IPv4 报文头，IP 工具函数，子网计算，路由表（最长前缀匹配），NAT 模拟 |
| `src/demos/routing.h/cpp` | Dijkstra 算法，链路状态路由演示 |

**你现在能回答：**
- IPv4 报文头有哪些字段？TTL 和 Protocol 各有什么用？
- 子网掩码的本质是什么？如何从 IP/前缀长度算出网络地址和广播地址？
- 最长前缀匹配算法是如何工作的？
- 链路状态算法（OSPF）和距离向量算法（RIP）的区别是什么？
- NAT 是如何让多台内网主机共享一个公网 IP 的？
- Traceroute 的实现原理是什么？为什么利用 TTL 就能发现每一跳路由器？

---

## 进入第四阶段的前提

满足以下条件后，再看第四阶段手册：

- [ ] 子网计算工具能正确计算三种不同 CIDR 的子网信息
- [ ] 路由表最长前缀匹配结果正确
- [ ] Dijkstra 路由能打印出完整路径
- [ ] NAT 映射表能正确建立和查询
- [ ] 理解 IP 层是"尽力而为"（不保证送达），可靠性靠传输层保证

---

## 常见问题

**Q：`stringToIP` 和 `ipToString` 转换时字节序是什么？**  
A：`stringToIP("192.168.1.1")` 应该返回 `0xC0A80101`（大端，网络字节序），存储在 `struct` 里对应真实 IP 报文中的格式。`ipToString` 时从高字节开始取，`(ip >> 24) & 0xFF` 就是第一个数字（192）。

**Q：Dijkstra 用 `std::map` 存图性能够吗？**  
A：本演示节点数很少（十几个），完全够用。如果节点数上千，应改用 `std::unordered_map`，查找从 O(log n) 降到 O(1)。

**Q：NAT 之后内网主机能被公网主动访问吗？**  
A：不能，这是 NAT 的"副作用"——NAT 表条目只有内网主机主动发包后才会创建。公网直接发包来（没有对应 NAT 条目），路由器不知道转发给哪台内网主机，会直接丢弃。这就是为什么家庭用户跑服务器需要"端口映射"（手动在路由器上添加静态 NAT 条目）。

**Q：IPv6 和 IPv4 的区别是什么？这个 Demo 为什么只实现 IPv4？**  
A：IPv6 最大变化是地址从 32 位扩展到 128 位（解决 IP 地址耗尽问题），报文头简化（固定40字节，去掉了头部校验和和分片字段）。本 Demo 选 IPv4 是因为 IPv4 报文头字段更多，能学到的知识点更丰富（分片、TTL、校验和等）。
