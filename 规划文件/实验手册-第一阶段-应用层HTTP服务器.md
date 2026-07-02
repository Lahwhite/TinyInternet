# 实验手册 · 第一阶段：应用层 —— 手写 HTTP 服务器

> **阶段目标：** 不用任何网络框架，用 C++ POSIX socket API 从零实现一个 HTTP/1.1 服务器，能处理真实浏览器发来的 GET / POST 请求并返回响应。  
> **预计时间：** 2周，每天约1小时  
> **本阶段涉及文件：**
> ```
> internet/
> ├── CMakeLists.txt          ← 本阶段创建
> └── src/
>     ├── main.cpp            ← 本阶段创建
>     ├── utils/
>     │   └── logger.h        ← 本阶段创建（分层日志工具）
>     └── layers/
>         └── application.h/cpp  ← 本阶段创建（HTTP 服务器核心）
> ```
> **本阶段不涉及：** `transport.h` / `network.h` / `datalink.h` / `physical.h`，这些留给后续阶段，现在不要创建。

---

## 实验一：搭建项目，让程序跑起来

### 目标
写一个最简单的 C++ 程序，用 CMake 编译，能运行并打印 "Hello, Network!"。

### 背景知识
CMake 是 C++ 项目最常用的构建工具。你不需要手动写编译命令，只需要写一个 `CMakeLists.txt` 描述"这个项目有哪些文件、用什么标准编译"，CMake 替你生成编译指令。

### 步骤

**1. 创建目录结构**

在 `internet/` 下手动创建以下目录和空文件：
```
internet/
├── CMakeLists.txt
└── src/
    ├── utils/
    ├── layers/
    └── main.cpp
```

**2. 编写 `CMakeLists.txt`**

打开 `CMakeLists.txt`，填写以下内容（每一行都理解它的含义再写）：

| 你需要声明的内容 | CMake 指令 | 说明 |
|---|---|---|
| CMake 最低版本 | `cmake_minimum_required(VERSION 3.10)` | 固定写法 |
| 项目名称 | `project(NetworkDemo)` | 随意起名 |
| C++ 标准 | `set(CMAKE_CXX_STANDARD 17)` | 使用 C++17 |
| 可执行文件由哪些源文件组成 | `add_executable(netdemo src/main.cpp)` | 现在只有 main.cpp |
| 头文件搜索路径 | `target_include_directories(netdemo PRIVATE src)` | 让编译器能找到 src/ 下的头文件 |

> ⚠️ **注意：** 后续每增加一个 `.cpp` 文件，都需要把它加进 `add_executable` 的列表里。这一点很重要，后续阶段会反复用到。

**3. 编写 `src/main.cpp`**

先写最简单的入口：
```cpp
#include <iostream>

int main() {
    std::cout << "Hello, Network!" << std::endl;
    return 0;
}
```

**4. 编译并运行**

在终端中执行（在 `internet/` 目录下）：
```bash
mkdir build
cd build
cmake ..
make
./netdemo
```

看到 `Hello, Network!` 输出，实验一完成。

### 检查点
- [ ] `cmake ..` 没有报错
- [ ] `make` 编译成功
- [ ] `./netdemo` 输出了 `Hello, Network!`

---

## 实验二：实现 Logger，奠定分层日志基础

### 目标
在 `utils/logger.h` 中实现一个简单的分层日志工具，用 ANSI 颜色和缩进区分每一层，后续所有阶段都会用到它。

### 背景知识
整个 Demo 的"输出"就是终端日志。不同层用不同颜色，配合缩进，能直观呈现数据在协议栈中自顶向下封装、自底向上解封装的过程。

ANSI 颜色代码：
```
\033[0m   → 重置（恢复默认颜色）
\033[31m  → 红色
\033[32m  → 绿色
\033[33m  → 黄色
\033[34m  → 蓝色
\033[35m  → 紫色
\033[36m  → 青色
\033[37m  → 白色
```

### 步骤

**1. 编写 `src/utils/logger.h`**

这是纯头文件，不需要对应的 `.cpp`：

```
需要定义：

// 每层对应的缩进层级（应用层=0，物理层=6）
enum class Layer {
    APPLICATION = 0,
    PRESENTATION,
    SESSION,
    TRANSPORT,
    NETWORK,
    DATALINK,
    PHYSICAL
};

// 日志函数
// 输出格式：[颜色][层名][缩进] 消息内容
void log(Layer layer, const std::string& msg);
```

各层的颜色和名称建议：

| Layer | 颜色 | 层名标签 |
|-------|------|---------|
| APPLICATION | 绿色 `\033[32m` | `[应用层]` |
| PRESENTATION | 青色 `\033[36m` | `[表示层]` |
| SESSION | 紫色 `\033[35m` | `[会话层]` |
| TRANSPORT | 黄色 `\033[33m` | `[传输层]` |
| NETWORK | 蓝色 `\033[34m` | `[网络层]` |
| DATALINK | 红色 `\033[31m` | `[链路层]` |
| PHYSICAL | 白色 `\033[37m` | `[物理层]` |

缩进：每层比上一层多两个空格，即 `APPLICATION` 无缩进，`PHYSICAL` 有 12 个空格缩进。

**2. 在 `main.cpp` 中测试 logger**

```cpp
#include "utils/logger.h"

int main() {
    log(Layer::APPLICATION, "这是应用层的消息");
    log(Layer::TRANSPORT,   "这是传输层的消息");
    log(Layer::PHYSICAL,    "这是物理层的消息");
    return 0;
}
```

运行后终端应该显示带颜色和缩进的分层输出。

### 检查点
- [ ] 编译通过
- [ ] 终端输出有颜色区分
- [ ] 不同层的缩进层级正确（应用层顶格，物理层最靠右）

---

## 实验三：理解 Socket，实现 TCP 监听

### 目标
用 POSIX socket API 创建一个 TCP 服务器，监听端口 8080，能接收连接（暂时不处理请求，只打印"有客户端连接了"）。

### 背景知识：Socket 是什么

Socket（套接字）是操作系统提供的网络通信接口，你可以把它理解为一个"网络文件描述符"——就像读写文件用 `open()` / `read()` / `write()`，网络通信用 `socket()` / `recv()` / `send()`。

TCP 服务器的建立流程：

```
socket()   → 创建一个套接字（此时只是一个描述符，没有绑定任何地址）
   ↓
bind()     → 把套接字绑定到本机某个端口（告诉OS：这个端口的数据给我）
   ↓
listen()   → 开始监听，等待客户端连接（backlog 参数：同时排队等待的最大连接数）
   ↓
accept()   → 阻塞等待，直到有客户端连入，返回一个新的套接字（专门和这个客户端通信）
   ↓
recv()/send() → 通过新套接字和客户端收发数据
   ↓
close()    → 关闭连接
```

`accept()` 返回的是一个**新的**套接字描述符，原来的监听套接字继续等待下一个连接。这是 TCP 服务器的关键设计。

### 步骤

**1. 编写 `src/layers/application.h`**

声明 `HttpServer` 类的接口：
```
class HttpServer {
public:
    HttpServer(int port);   // 创建套接字，绑定端口
    void run();             // 开始监听，循环 accept
    ~HttpServer();          // 关闭套接字

private:
    int serverFd;           // 监听套接字
    int port;
};
```

**2. 编写 `src/layers/application.cpp`**

需要 include 的头文件（POSIX socket 相关）：
```cpp
#include <sys/socket.h>   // socket, bind, listen, accept
#include <netinet/in.h>   // sockaddr_in
#include <unistd.h>       // close, read, write
#include <arpa/inet.h>    // inet_ntoa（IP地址转字符串）
#include <cstring>        // memset
```

**构造函数实现步骤：**

```
1. serverFd = socket(AF_INET, SOCK_STREAM, 0)
   - AF_INET：IPv4
   - SOCK_STREAM：TCP（流式套接字）
   - 返回值是文件描述符，-1 表示失败

2. 设置 SO_REUSEADDR（防止端口被占用时报错）：
   int opt = 1;
   setsockopt(serverFd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));

3. 填写地址结构：
   struct sockaddr_in addr;
   memset(&addr, 0, sizeof(addr));
   addr.sin_family = AF_INET;
   addr.sin_port = htons(port);      // htons：主机字节序转网络字节序
   addr.sin_addr.s_addr = INADDR_ANY; // 监听所有网卡

4. bind(serverFd, (struct sockaddr*)&addr, sizeof(addr))

5. listen(serverFd, 10)   // backlog=10，最多10个连接排队
```

> **字节序说明：** 网络传输中，多字节整数统一用**大端序**（高字节在前）。本机可能是小端序（x86）。`htons()`（host to network short）负责把端口号从主机字节序转为网络字节序。后续凡是通过网络传输的整数都需要注意这一点。

**`run()` 函数实现步骤（暂时先只打印连接信息）：**

```cpp
while (true) {
    struct sockaddr_in clientAddr;
    socklen_t clientLen = sizeof(clientAddr);
    
    int clientFd = accept(serverFd, (struct sockaddr*)&clientAddr, &clientLen);
    if (clientFd < 0) continue;
    
    // 打印客户端 IP
    log(Layer::APPLICATION, "新连接来自: " + std::string(inet_ntoa(clientAddr.sin_addr)));
    
    close(clientFd);  // 暂时立即关闭，下一个实验再处理请求
}
```

**3. 更新 `CMakeLists.txt`**

把 `src/layers/application.cpp` 加入 `add_executable` 的文件列表。

**4. 修改 `main.cpp` 测试**

```cpp
#include "layers/application.h"

int main() {
    HttpServer server(8080);
    server.run();
    return 0;
}
```

编译运行后，在另一个终端执行：
```bash
curl http://localhost:8080/
```

你的服务器终端应该打印出 `新连接来自: 127.0.0.1`（然后 curl 会报连接被关闭，这是正常的）。

### 检查点
- [ ] 编译通过
- [ ] 服务器启动后终端阻塞（等待连接）
- [ ] 用 curl 连接后，服务器打印了客户端 IP
- [ ] 理解 `bind` / `listen` / `accept` 各自的作用

---

## 实验四：解析 HTTP 请求报文

### 目标
读取客户端发来的原始字节，解析为结构化的 HTTP 请求对象（方法、路径、头部、Body）。

### 背景知识：HTTP 请求报文结构

```
GET /index.html HTTP/1.1\r\n        ← 请求行：方法 + 路径 + 协议版本
Host: localhost:8080\r\n            ← 请求头（键值对，每行一个）
User-Agent: curl/7.64\r\n
Accept: */*\r\n
\r\n                                ← 空行：头部结束的标志
                                    ← Body（GET 请求通常没有 Body）
```

关键点：
- 每行以 `\r\n` 结束（不是 `\n`！）
- 头部和 Body 之间是一个空行（即 `\r\n\r\n`）
- 头部格式：`Key: Value\r\n`，`Key` 和 `Value` 之间是 `: `（冒号加空格）

### 步骤

**1. 在 `application.h` 中新增请求结构体**

```cpp
struct HttpRequest {
    std::string method;    // "GET" / "POST" 等
    std::string path;      // "/index.html"
    std::string version;   // "HTTP/1.1"
    std::map<std::string, std::string> headers;  // 所有头部
    std::string body;      // Body 内容
};
```

**2. 新增解析函数**

```cpp
HttpRequest parseRequest(const std::string& raw);
```

解析逻辑：

```
1. 找到第一个 \r\n，提取请求行
   用空格分割请求行，得到 method / path / version

2. 逐行解析头部，直到遇到空行（\r\n\r\n）
   每行用 ": " 分割，得到 key / value
   存入 headers map

3. 空行之后的内容是 Body
   Body 的长度由 Content-Length 头部指定（如果有的话）
```

> **提示：** 字符串处理建议用 `std::string::find()` 查找子串位置，`std::string::substr()` 切割子串，`std::istringstream` 按空格分割请求行。

**3. 在 `run()` 中读取请求并解析**

```cpp
// 读取请求数据（简单起见先读 4096 字节）
char buffer[4096] = {0};
recv(clientFd, buffer, sizeof(buffer) - 1, 0);
std::string rawRequest(buffer);

// 解析
HttpRequest req = parseRequest(rawRequest);

// 打印解析结果（调试用）
log(Layer::APPLICATION, "方法: " + req.method);
log(Layer::APPLICATION, "路径: " + req.path);
log(Layer::APPLICATION, "协议: " + req.version);
for (auto& [k, v] : req.headers) {
    log(Layer::APPLICATION, "头部: " + k + " = " + v);
}
```

**4. 测试**

运行服务器，用 curl 发送请求：
```bash
curl -v http://localhost:8080/hello
```

`-v` 参数会显示 curl 发出的原始请求，对比你解析出来的结果是否一致。

### 检查点
- [ ] 能正确解析 GET 请求的方法、路径、协议版本
- [ ] 能正确解析所有请求头部
- [ ] 理解 `\r\n` 和 `\r\n\r\n` 在 HTTP 报文中的作用

---

## 实验五：构造 HTTP 响应，返回内容

### 目标
根据请求路径，构造对应的 HTTP 响应报文并发送，让 curl 或浏览器能看到响应内容。

### 背景知识：HTTP 响应报文结构

```
HTTP/1.1 200 OK\r\n                 ← 响应行：协议版本 + 状态码 + 状态文本
Content-Type: text/html\r\n         ← 响应头
Content-Length: 13\r\n
\r\n                                ← 空行
Hello, World!                       ← Body
```

常用状态码：

| 状态码 | 含义 | 什么时候用 |
|--------|------|-----------|
| 200 OK | 成功 | 正常请求 |
| 301 Moved Permanently | 永久重定向 | URL 改变，浏览器以后直接访问新地址 |
| 404 Not Found | 未找到 | 请求的路径不存在 |
| 400 Bad Request | 请求格式错误 | 解析失败时 |
| 500 Internal Server Error | 服务器内部错误 | 处理过程中出现异常 |

### 步骤

**1. 在 `application.h` 中新增响应结构体**

```cpp
struct HttpResponse {
    int statusCode = 200;
    std::string statusText = "OK";
    std::map<std::string, std::string> headers;
    std::string body;

    std::string serialize() const;  // 序列化为原始字符串
};
```

**2. 实现 `serialize()`**

```
格式：
"HTTP/1.1 " + statusCode + " " + statusText + "\r\n"
对每个 header：key + ": " + value + "\r\n"
"\r\n"
body
```

注意：如果有 Body，必须设置 `Content-Length` 头，值等于 Body 的字节数（不是字符数，注意 UTF-8 多字节字符）。

**3. 实现路由分发**

在 `run()` 中，根据请求路径返回不同内容：

```cpp
HttpResponse buildResponse(const HttpRequest& req) {
    HttpResponse resp;
    
    if (req.path == "/") {
        resp.body = "<h1>Welcome to NetworkDemo!</h1>";
        resp.headers["Content-Type"] = "text/html; charset=utf-8";
    } else if (req.path == "/hello") {
        resp.body = "Hello, World!";
        resp.headers["Content-Type"] = "text/plain";
    } else {
        resp.statusCode = 404;
        resp.statusText = "Not Found";
        resp.body = "404 Not Found";
        resp.headers["Content-Type"] = "text/plain";
    }
    
    resp.headers["Content-Length"] = std::to_string(resp.body.size());
    return resp;
}
```

**4. 发送响应**

```cpp
HttpResponse resp = buildResponse(req);
std::string rawResp = resp.serialize();
send(clientFd, rawResp.c_str(), rawResp.size(), 0);

log(Layer::APPLICATION, "响应: " + std::to_string(resp.statusCode) + " " + resp.statusText);
```

**5. 用浏览器测试**

启动服务器，在浏览器中访问 `http://localhost:8080/`，应该能看到 "Welcome to NetworkDemo!"。

访问 `http://localhost:8080/nonexistent`，应该看到 404。

### 检查点
- [ ] 浏览器能正常访问 `/`，显示正确内容
- [ ] 访问不存在的路径返回 404
- [ ] `Content-Length` 值正确（用 curl -v 查看响应头验证）

---

## 实验六：支持 Keep-Alive 持久连接

### 目标
修改服务器，支持 HTTP/1.1 的 Keep-Alive 特性：一次 TCP 连接可以连续发送多个 HTTP 请求，而不是每次请求都重新建立连接。

### 背景知识

HTTP/1.0：每次请求后服务器立即关闭连接，下次请求需要重新三次握手，效率低。

HTTP/1.1：默认开启 Keep-Alive，一条 TCP 连接可以复用，直到一方主动发送 `Connection: close` 或超时。

判断是否 Keep-Alive：
```
检查请求头 Connection 字段：
- "keep-alive" → 保持连接
- "close"      → 处理完这次请求后关闭连接
HTTP/1.1 默认是 keep-alive（即使没有这个头）
```

### 步骤

**1. 修改 `run()` 中的连接处理逻辑**

把原来"处理完立即 close"改为循环处理：

```
accept 到新连接后：
while (连接未关闭) {
    recv 读取请求
    if 读取失败或读到 0 字节: break（客户端关闭了连接）
    
    parseRequest 解析请求
    buildResponse 构造响应
    
    // 判断是否 keep-alive
    bool keepAlive = true;
    auto it = req.headers.find("Connection");
    if (it != req.headers.end() && it->second == "close") {
        keepAlive = false;
    }
    
    // 响应头加上 Connection 字段
    if (keepAlive) {
        resp.headers["Connection"] = "keep-alive";
    } else {
        resp.headers["Connection"] = "close";
        break;  // 发送响应后退出循环
    }
    
    send 发送响应
}
close(clientFd)
```

**2. 测试 Keep-Alive**

用 curl 发送多个请求，观察是否复用了同一个连接：
```bash
curl -v --http1.1 http://localhost:8080/ http://localhost:8080/hello
```

curl 会在输出中显示是否复用了连接（`Re-using existing connection`）。

### 检查点
- [ ] 服务器能处理同一连接的多次请求
- [ ] `Connection: close` 时正确关闭连接
- [ ] 理解 Keep-Alive 解决了什么问题

---

## 实验七：支持 POST 请求和 Body 解析（可选，强烈建议做）

### 目标
处理带有请求体的 POST 请求，解析 JSON 格式的 Body，返回对应响应。

### 背景知识

POST 请求与 GET 的区别在于有 Body：
```
POST /echo HTTP/1.1\r\n
Host: localhost:8080\r\n
Content-Type: application/json\r\n
Content-Length: 27\r\n
\r\n
{"name": "NetworkDemo"}
```

读取 Body 要根据 `Content-Length` 头来确定读多少字节，不能无限读。

### 步骤

**1. 修改 `parseRequest`，正确读取 Body**

```
在解析完所有头部后：
1. 检查 headers 中是否有 Content-Length
2. 如果有，从 \r\n\r\n 之后读取指定字节数作为 Body
3. 如果没有，Body 为空
```

**2. 新增 `/echo` 路由**

把请求 Body 原样返回：

```cpp
} else if (req.path == "/echo" && req.method == "POST") {
    resp.body = req.body;
    resp.headers["Content-Type"] = req.headers["Content-Type"];
}
```

**3. 测试**

```bash
curl -X POST http://localhost:8080/echo \
     -H "Content-Type: application/json" \
     -d '{"name": "NetworkDemo"}'
```

应该收到原样返回的 JSON。

### 检查点
- [ ] POST 请求的 Body 被正确读取
- [ ] `/echo` 路由能原样返回 Body

---

## 阶段总结

完成本阶段后，你拥有了：

| 文件 | 内容 |
|------|------|
| `CMakeLists.txt` | 可扩展的构建文件，后续加新文件只需追加 |
| `src/utils/logger.h` | 分层日志工具，后续所有阶段复用 |
| `src/layers/application.h/cpp` | 完整的 HTTP/1.1 服务器：监听、解析请求、路由、构造响应、Keep-Alive |
| `src/main.cpp` | 程序入口（后续会持续修改这个文件） |

**你现在能回答：**
- HTTP 是什么协议？请求报文和响应报文的结构是什么？
- `socket` / `bind` / `listen` / `accept` 各做了什么？
- Keep-Alive 是什么，解决了什么问题？
- 状态码 200 / 301 / 404 / 500 各代表什么？
- `Content-Length` 的作用是什么？如果不设置会怎样？

---

## 进入第二阶段的前提

满足以下所有条件后，再看第二阶段手册：

- [ ] 浏览器能访问服务器，返回正确内容
- [ ] 能正确解析 GET 和 POST 请求的所有字段
- [ ] Keep-Alive 已实现，curl 可以复用连接
- [ ] Logger 已实现，终端输出有颜色分层显示
- [ ] 理解 HTTP 报文格式，能在纸上写出一个完整的 GET 请求报文

---

## 常见问题

**Q：`bind` 报错 "Address already in use"？**  
A：上次运行的进程还占用着端口。有两种解法：  
1. 等几秒（TIME_WAIT 状态过期）再运行  
2. 确认你已经设置了 `SO_REUSEADDR`（实验三的步骤2），这个选项允许立即重用端口

**Q：`curl` 发请求但服务器没有打印任何东西？**  
A：检查是否在 `accept()` 返回后才打印，而不是在之前。`accept()` 是阻塞的，没有连接时会一直等待。

**Q：浏览器请求后一直转圈不返回？**  
A：检查是否在 `send()` 后调用了 `close(clientFd)`（或者 Keep-Alive 下的循环是否在空读时正确退出），没有关闭连接则浏览器会一直等待更多数据。

**Q：收到的请求 Body 是空的？**  
A：检查 `recv()` 的读取大小。如果 Body 比较大，4096 字节可能不够，需要循环读取直到读完 `Content-Length` 指定的字节数。第一阶段用小 Body 测试先忽略这个问题，后续可以完善。

**Q：`Content-Length` 写的是字符数但浏览器解析出错？**  
A：`Content-Length` 是**字节数**，不是字符数。ASCII 字符一字节等于一字符，但中文在 UTF-8 编码下每个字符是 3 字节。应该用 `resp.body.size()`（返回字节数），而不是手动计算字符个数。
