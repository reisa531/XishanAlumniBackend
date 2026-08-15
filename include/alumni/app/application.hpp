#pragma once

// 头文件（.hpp）声明模块“提供什么”，同名源文件（.cpp）负责“怎样实现”。
// 使用者只需包含本文件即可认识 Application 的公开接口，无需看到路由注册细节。
#include "alumni/config/config.hpp"
#include "alumni/core/endpoint.hpp"

#include <crow.h>

// C++17 的嵌套命名空间写法，等价于 namespace alumni { namespace app { ... } }。
// 命名空间既避免大型项目中的同名冲突，也表达该类型属于应用层。
namespace alumni::app {

// Application 是 HTTP 服务的“组合根”：它把运行配置、Crow 实例和路由组装成
// 一个可启动的对象。业务入口集中在这里，main() 因而只需负责启动与异常边界。
class Application {
public:
    // explicit 禁止 Config 被意外地隐式转换成 Application。
    // 参数按值接收，既允许复制左值，也能高效接收 Config::from_environment()
    // 返回的临时对象；实现中再用 std::move 把资源转入 config_。
    explicit Application(config::Config config);

    // 启动 Crow 事件循环。该调用通常会阻塞，直到服务收到停止信号。
    void run();

private:
    // 以下函数是内部实现细节：调用者不能绕过 Application 自行注册半套路由。
    void register_routes();
    void register_endpoint(const core::EndpointSpec& endpoint);

    // const 表示处理请求时不会修改 Application 的可观察成员状态。
    // [[nodiscard]] 提醒调用者：生成的 HTTP 响应不应被无意丢弃。
    [[nodiscard]] crow::response handle_stub(
        const crow::request& request,
        const core::EndpointSpec& endpoint) const;

    // static 成员函数不依赖某个 Application 实例，可作为类内部的通用辅助函数。
    [[nodiscard]] static crow::response json_error(int status, const char* message);
    [[nodiscard]] static bool has_bearer_token(const crow::request& request);

    // 两个成员都按值持有，Application 对它们拥有完整且一致的生命周期。
    // 因此这里不需要裸指针、std::unique_ptr 或 std::shared_ptr：对象离开作用域时，
    // 成员会按声明的逆序自动析构，这正是 RAII（资源获取即初始化）的基本思想。
    config::Config config_;
    crow::SimpleApp app_;
};

}  // namespace alumni::app
