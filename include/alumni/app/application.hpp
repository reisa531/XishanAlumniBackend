#pragma once

#include "alumni/config/config.hpp"
#include "alumni/core/endpoint.hpp"

#include <crow.h>

namespace alumni::app {

class Application {
public:
    explicit Application(config::Config config);

    void run();

private:
    void register_routes();
    void register_endpoint(const core::EndpointSpec& endpoint);
    [[nodiscard]] crow::response handle_stub(
        const crow::request& request,
        const core::EndpointSpec& endpoint) const;

    [[nodiscard]] static crow::response json_error(int status, const char* message);
    [[nodiscard]] static bool has_bearer_token(const crow::request& request);

    config::Config config_;
    crow::SimpleApp app_;
};

}  // namespace alumni::app

