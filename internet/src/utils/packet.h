#pragma once

#include <string>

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