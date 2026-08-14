#pragma once

#include <string_view>

namespace alumni::core {

enum class HttpMethod { get, post };

enum class Access {
    public_access,
    authenticated,
    member,
    visitor,
    class_admin,
    creator,
    super_admin,
    conditional
};

struct EndpointSpec {
    HttpMethod method;
    std::string_view path;
    Access access;
    std::string_view module;
    std::string_view summary;
};

}  // namespace alumni::core

