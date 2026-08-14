#include "alumni/app/application.hpp"

#include "alumni/core/endpoint_catalog.hpp"

#include <string>
#include <utility>

namespace alumni::app {

Application::Application(config::Config config) : config_(std::move(config)) {
    register_routes();
}

void Application::run() {
    app_.bindaddr(config_.host)
        .port(config_.port)
        .concurrency(config_.threads)
        .run();
}

void Application::register_routes() {
    CROW_ROUTE(app_, "/health")([this] {
        crow::json::wvalue body;
        body["status"] = "ok";
        body["service"] = "xishan-alumni-backend";
        body["version"] = "0.1.0";
        body["environment"] = config_.environment;
        crow::response response{200, body};
        response.set_header("Cache-Control", "no-store");
        return response;
    });

    for (const auto& endpoint : core::endpoint_catalog()) {
        register_endpoint(endpoint);
    }

    CROW_CATCHALL_ROUTE(app_)([](const crow::request& request) {
        crow::json::wvalue body;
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
    auto& route = app_.route_dynamic(std::string{endpoint.path});
    if (endpoint.method == core::HttpMethod::get) {
        route.methods(crow::HTTPMethod::GET);
    } else {
        route.methods(crow::HTTPMethod::POST);
    }

    route([this, endpoint](const crow::request& request) {
        return handle_stub(request, endpoint);
    });
}

crow::response Application::handle_stub(
    const crow::request& request,
    const core::EndpointSpec& endpoint) const {
    if (endpoint.access != core::Access::public_access && !has_bearer_token(request)) {
        return json_error(401, "请先登录");
    }

    // A syntactically valid token is deliberately not treated as an authenticated
    // session until the session repository and authentication service are wired.
    if (endpoint.access != core::Access::public_access) {
        return json_error(401, "会话服务尚未实现");
    }

    return json_error(501, "接口尚未实现");
}

crow::response Application::json_error(int status, const char* message) {
    crow::json::wvalue body;
    body["error"] = message;
    crow::response response{status, body};
    response.set_header("Content-Type", "application/json; charset=utf-8");
    response.set_header("Cache-Control", "no-store");
    return response;
}

bool Application::has_bearer_token(const crow::request& request) {
    const std::string authorization = request.get_header_value("Authorization");
    constexpr std::string_view prefix{"Bearer "};
    return authorization.size() > prefix.size() && authorization.starts_with(prefix);
}

}  // namespace alumni::app
