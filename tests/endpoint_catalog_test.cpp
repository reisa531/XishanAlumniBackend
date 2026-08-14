#include "alumni/core/endpoint_catalog.hpp"

#include <algorithm>
#include <cassert>
#include <set>
#include <string>

int main() {
    const auto endpoints = alumni::core::endpoint_catalog();
    assert(endpoints.size() == 90);

    const auto public_count = std::ranges::count_if(endpoints, [](const auto& endpoint) {
        return endpoint.access == alumni::core::Access::public_access;
    });
    assert(public_count == 2);

    std::set<std::string> route_keys;
    for (const auto& endpoint : endpoints) {
        const char* method = endpoint.method == alumni::core::HttpMethod::get ? "GET " : "POST ";
        assert(route_keys.emplace(std::string{method} + std::string{endpoint.path}).second);
    }

    const auto upload = std::ranges::find_if(endpoints, [](const auto& endpoint) {
        return endpoint.path == "/api/upload";
    });
    assert(upload != endpoints.end());
    assert(upload->method == alumni::core::HttpMethod::post);
    assert(upload->access == alumni::core::Access::authenticated);
}
