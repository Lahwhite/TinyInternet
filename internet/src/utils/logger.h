#pragma once

#include <string>
#include <iostream>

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
inline void log(Layer layer, const std::string& msg) {
    // 各层颜色代码
    static const char* colors[] = {
        "\033[32m",  // APPLICATION  绿色
        "\033[36m",  // PRESENTATION 青色
        "\033[35m",  // SESSION      紫色
        "\033[33m",  // TRANSPORT    黄色
        "\033[34m",  // NETWORK      蓝色
        "\033[31m",  // DATALINK     红色
        "\033[37m",  // PHYSICAL     白色
    };

    // 各层名称标签
    static const char* names[] = {
        "[应用层]",
        "[表示层]",
        "[会话层]",
        "[传输层]",
        "[网络层]",
        "[链路层]",
        "[物理层]",
    };

    int idx = static_cast<int>(layer);

    // 缩进：每层比上一层多两个空格，APPLICATION 无缩进
    std::string indent(idx * 2, ' ');

    std::cout << colors[idx] << names[idx] << " " << indent << msg << "\033[0m" << std::endl;
}