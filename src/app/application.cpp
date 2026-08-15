// 先包含自己的头文件，可以尽早发现 application.hpp 是否遗漏了必要依赖。
#include "alumni/app/application.hpp"

// 端点目录只在实现路由注册时使用，因此留在 .cpp，避免扩大公开头文件的依赖。
#include "alumni/core/endpoint_catalog.hpp"

#include <string>
#include <utility>

namespace alumni::app {

// 成员初始化列表发生在构造函数体之前。config_ 取得参数中字符串等资源的所有权，
// app_ 则按成员声明顺序默认构造；进入函数体时，两者都已经是有效对象。
Application::Application(config::Config config) : config_(std::move(config)) {
    // 把“构造完成”定义为“路由已经注册完成”，可以避免生成一个忘记初始化路由的应用。
    register_routes();
}

void Application::run() {
    // Crow 的这些配置函数都返回当前应用的引用，所以可以使用链式调用。
    // run() 会校验路由、建立监听并进入阻塞式事件循环；事件循环运行期间，
    // Application 局部对象仍然存活，因此路由 lambda 捕获的 this 始终有效。
    app_.bindaddr(config_.host)
        .port(config_.port)
        .concurrency(config_.threads)
        .run();
}

void Application::register_routes() {
    // CROW_ROUTE 创建一条路由规则，紧随其后的 lambda 是请求到达时执行的处理器。
    // [this] 让 lambda 能读取 config_；处理器可能由多个工作线程并发调用，
    // 当前实现只读取成员并操作各自的局部变量，不共享可变的请求状态。
    CROW_ROUTE(app_, "/health")([this] {
        // wvalue 是 Crow 提供的可写 JSON 值，给字段赋值即可构造响应体。
        crow::json::wvalue body;
        body["status"] = "ok";
        body["service"] = "xishan-alumni-backend";
        body["version"] = "0.1.0";
        body["environment"] = config_.environment;

        // 花括号执行直接初始化：这里用状态码 200 与 JSON 构造响应对象。
        crow::response response{200, body};
        // 健康状态可能随时变化，明确要求客户端和代理不要缓存旧结果。
        response.set_header("Cache-Control", "no-store");
        return response;
    });

    // endpoint_catalog() 返回端点元数据的只读视图。const auto& 避免在循环中
    // 复制每一项，并保证注册函数不能改写这份全局目录。
    for (const auto& endpoint : core::endpoint_catalog()) {
        register_endpoint(endpoint);
    }

    // catch-all 只处理前面规则均未匹配的请求，把框架默认错误统一成 JSON。
    CROW_CATCHALL_ROUTE(app_)([](const crow::request& request) {
        crow::json::wvalue body;
        // string_view 只借用 request.url 的字符，不分配新字符串；该视图只在本次
        // 请求处理期间使用，所以不会超过 request 的生命周期。starts_with 是 C++20 API。
        body["error"] = std::string_view{request.url}.starts_with("/api/")
            ? "接口不存在"
            : "资源不存在";
        crow::response response{404, body};
        response.set_header("Content-Type", "application/json; charset=utf-8");
        response.set_header("Cache-Control", "no-store");
        return response;
    });
}

void Application::register_endpoint(const core::EndpointSpec& endpoint) {
    // 目录中的 path 是不拥有内存的 string_view，而 Crow 的动态路由接口接收
    // std::string；显式构造拥有字符数据的字符串，也让这个生命周期转换一目了然。
    auto& route = app_.route_dynamic(std::string{endpoint.path});

    // 端点目录使用项目自己的强类型枚举，此处是它与 Crow HTTP 枚举的适配边界。
    if (endpoint.method == core::HttpMethod::get) {
        route.methods(crow::HTTPMethod::GET);
    } else {
        route.methods(crow::HTTPMethod::POST);
    }

    // this 用于调用成员函数；endpoint 按值捕获，避免闭包保存形参引用而产生悬空引用。
    // EndpointSpec 的字符串视图最终指向静态端点目录中的字符串字面量，因此复制后有效。
    route([this, endpoint](const crow::request& request) {
        return handle_stub(request, endpoint);
    });
}

// 真实业务服务尚未接入时，所有目录端点共用这个占位处理器。
// 它让“路由契约已经登记”和“业务逻辑已经实现”保持为两个清晰阶段。
crow::response Application::handle_stub(
    const crow::request& request,
    const core::EndpointSpec& endpoint) const {
    // public_access 端点（目前为注册、登录）无需令牌；其他端点先检查请求头外形。
    if (endpoint.access != core::Access::public_access && !has_bearer_token(request)) {
        return json_error(401, "请先登录");
    }

    // Bearer 字符串“看起来正确”不等于身份已经验证。会话仓储与认证服务接入前，
    // 受保护端点仍返回 401；这种安全能力缺失时默认拒绝的策略称为 fail-closed。
    if (endpoint.access != core::Access::public_access) {
        return json_error(401, "会话服务尚未实现");
    }

    // 能到这里的是公开端点，但其业务仍未实现；501 准确表达“服务器不支持该功能”。
    return json_error(501, "接口尚未实现");
}

crow::response Application::json_error(int status, const char* message) {
    // 统一构造错误格式，避免每个处理器重复设置 JSON 字段和缓存策略。
    crow::json::wvalue body;
    body["error"] = message;
    crow::response response{status, body};
    // charset=utf-8 明确中文消息的编码；no-store 防止缓存认证等动态错误。
    response.set_header("Content-Type", "application/json; charset=utf-8");
    response.set_header("Cache-Control", "no-store");
    return response;
}

bool Application::has_bearer_token(const crow::request& request) {
    // Crow 在请求头缺失时会返回空字符串。这里取得自有字符串，随后可安全创建视图比较。
    const std::string authorization = request.get_header_value("Authorization");
    // constexpr 使固定前缀可在编译期建立；string_view 比较时不会复制字符。
    constexpr std::string_view prefix{"Bearer "};

    // size() 必须严格大于前缀长度，因此空令牌 "Bearer " 也会被拒绝。
    // 此函数只校验格式，不校验令牌真实性；真正认证应由后续会话服务完成。
    return authorization.size() > prefix.size() && authorization.starts_with(prefix);
}

}  // namespace alumni::app
