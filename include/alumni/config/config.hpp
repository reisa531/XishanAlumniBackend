#pragma once

#include <cstdint>
#include <filesystem>
#include <string>

namespace alumni::config {

// Config 是应用的“运行配置快照”：main() 在启动时创建一次，随后按值交给
// app::Application 保存。业务代码因此只依赖这个普通 C++ 对象，不需要到处调用
// std::getenv()，也更容易在测试中直接构造一份指定配置。
//
// 头文件只公开数据结构和加载入口；读取环境变量、字符串转整数等实现细节放在
// src/config/config.cpp。这样的“声明与定义分离”可以减少包含本头文件的编译单元
// 所需了解的细节，也避免把辅助函数暴露成公共 API。
struct Config {
    // 花括号中的值是“默认成员初始化器”。即使调用者只写 Config config;，这些
    // 成员也会先得到可用的基础值；from_environment() 再用非空环境变量覆盖它们。
    // host、port 和 threads 最终由 Application::run() 传给 Crow HTTP 服务器。
    std::string host{"0.0.0.0"};
    std::uint16_t port{3000};
    unsigned int threads{4};

    // environment 会出现在 /health 响应中，用来标识当前运行环境。
    std::string environment{"development"};

    // filesystem::path 比普通字符串更能表达“这是路径”。这两个相对路径目前是为
    // 后续持久化和上传功能预留的配置；加载配置不会创建目录，也不会检查其存在性。
    std::filesystem::path data_dir{"data"};
    std::filesystem::path upload_dir{"uploads"};

    // static 表示无需先有 Config 对象即可调用：Config::from_environment()。
    // [[nodiscard]] 提醒调用者不要无意丢弃返回的配置。PORT 或 APP_THREADS 若不是
    // 范围内的完整整数，实现会抛出 std::runtime_error，由 main() 的异常边界记录
    // 错误并以非零状态退出。
    [[nodiscard]] static Config from_environment();
};

}  // namespace alumni::config
