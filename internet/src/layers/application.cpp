#include <sstream>
#include <string>
#include <sys/socket.h>   // socket, bind, listen, accept
#include <netinet/in.h>   // sockaddr_in
#include <unistd.h>       // close, read, write
#include <arpa/inet.h>    // inet_ntoa（IP地址转字符串）
#include <cstring>        // memset

#include "../utils/logger.h"
#include "application.h"

HttpServer::HttpServer(int port) {
    serverFd = socket(AF_INET, SOCK_STREAM, 0);

    int opt = 1;
    setsockopt(serverFd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));

    struct sockaddr_in addr;
    memset(&addr, 0, sizeof(addr));
    addr.sin_family = AF_INET;
    addr.sin_port = htons(port);    // htons：主机字节序转网络字节序
    addr.sin_addr.s_addr = INADDR_ANY;    // 监听所有网卡

    if (bind(serverFd, (struct sockaddr*)&addr, sizeof(addr)) < 0) { 
        log(Layer::APPLICATION, "Bind failed!");
    }

    listen(serverFd, 10);   // backlog=10，最多10个连接排队
}

void HttpServer::run() {
    while (true) {
        struct sockaddr_in client_addr;
        socklen_t client_Len = sizeof(client_addr);

        int clientFd = accept(serverFd, (struct sockaddr*)&client_addr, &client_Len);
        if (clientFd < 0) {
            log(Layer::APPLICATION, "Accept Failed!");
            continue;
        }
        log(Layer::APPLICATION, "新连接来自: " + std::string(inet_ntoa(client_addr.sin_addr)));
        char buffer[4096] = {0};

        while (true) {
            memset(buffer, 0, sizeof(buffer));
            int n = recv(clientFd, buffer, sizeof(buffer) - 1, 0);
            if (n <= 0) { break; }
            std::string rawRequest(buffer);
            HttpRequest req = parseRequest(rawRequest);

            log(Layer::APPLICATION, req.method + " " + req.path + " " + req.version);
            for (auto& head : req.headers) {
                log(Layer::APPLICATION, "  头部: " + head.first + ": " + head.second);
            }
            if (!req.body.empty()) {
                log(Layer::APPLICATION, "  Body: " + req.body);
            }

            HttpResponse resp = buildResponse(req);

            bool keepAlive = true;
            auto it = req.headers.find("Connection");
            if (it != req.headers.end() && it->second == "close") {
                keepAlive = false;
            }

            if (keepAlive) {
                resp.headers["Connection"] = "keep-alive";
            } else {
                resp.headers["Connection"] = "close";
            }

            std::string rawResp = resp.serialize();
            send(clientFd, rawResp.c_str(), rawResp.size(), 0);

            log(Layer::APPLICATION, "响应: " + std::to_string(resp.statusCode) + " " + resp.statusText);

            if (!keepAlive) { break; }  // 先发完响应，再断开
        }

        close(clientFd);
    }
}

HttpServer::~HttpServer() {
    if (serverFd >= 0) {
        close(serverFd);
    }
}

std::string HttpResponse::serialize() const {
    std::string res = "HTTP/1.1 " + std::to_string(statusCode) + " " + statusText + "\r\n";
    for (auto& head : headers) {
        res += head.first + ": " + head.second + "\r\n";
    }
    res += "\r\n" + body;
    return res;
}

HttpRequest parseRequest(const std::string& raw) {
    HttpRequest http_request;
    size_t pos1 = raw.find("\r\n");
    std::string line = raw.substr(0, pos1);
    std::istringstream iss(line);
    iss >> http_request.method >> http_request.path >> http_request.version;

    size_t pos2 = raw.find("\r\n\r\n");
    std::string heads = raw.substr(pos1 + 2, pos2 - (pos1 + 2));
    iss = std::istringstream(heads);
    while (std::getline(iss, line)) {
        if (!line.empty() && line.back() == '\r') { line.pop_back(); }
        size_t pos = line.find(":");
        std::string key = line.substr(0, pos);
        std::string value = line.substr(pos + 2);
        http_request.headers[key] = value;
    }

    if (http_request.headers.find("Content-Length") != http_request.headers.end()) {
        http_request.body = raw.substr(pos2 + 4, std::stoi(http_request.headers["Content-Length"]));
    }

    return http_request;
}

HttpResponse buildResponse(HttpRequest& req) {
    HttpResponse resp;
    
    if (req.path == "/") {
        resp.body = "<h1>Welcome to NetworkDemo!</h1>";
        resp.headers["Content-Type"] = "text/html; charset=utf-8";
    } else if (req.path == "/hello") {
        resp.body = "Hello, World!";
        resp.headers["Content-Type"] = "text/plain";
    } else if (req.path == "/echo") {
        resp.body = req.body;
        resp.headers["Content-Type"] = req.headers["Content-Type"];
    } else {
        resp.statusCode = 404;
        resp.statusText = "Not Found";
        resp.body = "404 Not Found";
        resp.headers["Content-Type"] = "text/plain";
    }
    
    resp.headers["Content-Length"] = std::to_string(resp.body.size());
    return resp;
}