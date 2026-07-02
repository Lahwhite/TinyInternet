cmake_minimum_required(VERSION 3.10)

project(NetworkDemo)

set(CMAKE_CXX_STANDARD 17)

add_executable(netdemo src/main.cpp
    src/layers/application.cpp
    src/utils/packet.cpp
)

target_include_directories(netdemo PRIVATE src)