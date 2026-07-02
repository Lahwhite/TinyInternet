#pragma once

#include <string>
#include <map>

struct HttpRequest {
    std::string method;
    std::string path;
    std::string version;
    std::map<std::string, std::string> headers;
    std::string body;
};

struct HttpResponse {
    int statusCode = 200;
    std::string statusText = "OK";
    std::map<std::string, std::string> headers;
    std::string body;

    std::string serialize() const;  // 序列化为原始字符串
};

HttpRequest parseRequest(const std::string& raw);

HttpResponse buildResponse(HttpRequest& req);

class HttpServer {
public:
    HttpServer(int port);   // 创建套接字，绑定端口
    void run();             // 开始监听，循环 accept
    ~HttpServer();          // 关闭套接字

private:
    int serverFd;           // 监听套接字
    int port;
};