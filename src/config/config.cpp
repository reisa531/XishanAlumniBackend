#include "alumni/config/config.hpp"

#include <charconv>
#include <cstdlib>
#include <limits>
#include <stdexcept>
#include <string_view>
#include <thread>
#include <utility>

namespace alumni::config {
// 匿名命名空间让下面两个辅助函数只在当前 .cpp（编译单元）内可见。它们属于
// Config 的实现细节，不会成为其他模块可以依赖的公共接口。
namespace {

// 字符串配置采用统一规则：变量不存在或值为空字符串时使用 fallback，否则复制
// 环境变量的值。std::getenv() 返回的是进程环境拥有的 const char*，所以这里立即
// 复制进 std::string；返回对象不再依赖那段外部内存的生命周期。
[[nodiscard]] std::string environment_or(const char* name, std::string fallback) {
    const char* value = std::getenv(name);
    // fallback 按值传入，已经是本函数拥有的对象；不用它时由函数自动销毁，用它时
    // std::move() 可把内部缓冲区转交给返回值，避免一次不必要的深拷贝。
    return value == nullptr || *value == '\0' ? std::move(fallback) : std::string{value};
}

// 函数模板让同一套解析与范围检查同时服务于 uint16_t 端口和 unsigned int 线程数。
// T、minimum、maximum 共同保证“先按目标类型解析，再按该配置自己的规则校验”。
template <typename T>
[[nodiscard]] T parse_number(const char* name, T fallback, T minimum, T maximum) {
    const char* raw = std::getenv(name);
    if (raw == nullptr || *raw == '\0') {
        return fallback;
    }

    T value{};
    // string_view 只借用 raw 指向的字符，不复制也不拥有它们。它只在当前函数内使用，
    // 而进程环境在解析期间仍然存在，因此这里的借用关系是安全的。
    const std::string_view input{raw};

    // from_chars() 直接在 [data, data + size) 上做不依赖区域设置的数值转换。
    // 结构化绑定把结果拆为“停止位置”和“错误码”。除了转换本身成功，还要求停止
    // 位置恰好等于字符串末尾且数值在范围内；所以尾随字符、空白、溢出和越界值
    // 都不会被悄悄接受。
    const auto [end, error] = std::from_chars(input.data(), input.data() + input.size(), value);
    if (error != std::errc{} || end != input.data() + input.size() || value < minimum || value > maximum) {
        // 配置错误属于启动失败，而不是可继续运行的业务错误。异常会沿调用栈越过
        // from_environment()，最终由 main() 的 try/catch 统一输出并转换为退出码 1。
        throw std::runtime_error(std::string{name} + " contains an invalid number");
    }
    return value;
}

}  // namespace

Config Config::from_environment() {
    // 第一步先应用 config.hpp 中的默认成员初始化器；后面的赋值只负责覆盖。
    Config config;

    // .env.example 只是变量清单，程序并不会读取该文件；std::getenv() 只能看到启动
    // 进程前已写入当前进程环境的变量。空值与未设置都按“没有覆盖”处理。
    config.host = environment_or("APP_HOST", config.host);
    config.port = parse_number<std::uint16_t>("PORT", config.port, 1, std::numeric_limits<std::uint16_t>::max());

    // hardware_concurrency() 是系统给出的并发能力提示，也允许返回 0（无法判断）。
    // 能检测到时，它取代结构体里的 4 成为 APP_THREADS 未设置时的默认值；检测不到
    // 才保留 4。显式 APP_THREADS 始终优先，并被限制在 1～256。
    const auto detected_threads = std::thread::hardware_concurrency();
    const auto default_threads = detected_threads == 0 ? config.threads : detected_threads;
    config.threads = parse_number<unsigned int>("APP_THREADS", default_threads, 1, 256);

    // 这些字符串配置目前只区分“空/未设置”和“非空”，不做枚举、路径存在性等校验。
    // 给 path 成员赋 std::string 时会调用 filesystem::path 的转换来保存平台路径。
    config.environment = environment_or("APP_ENV", config.environment);
    config.data_dir = environment_or("APP_DATA_DIR", config.data_dir.string());
    config.upload_dir = environment_or("APP_UPLOAD_DIR", config.upload_dir.string());

    // 返回的是独立的配置值。调用方随后可移动/复制并长期保存，不依赖这里的局部变量。
    return config;
}

}  // namespace alumni::config
