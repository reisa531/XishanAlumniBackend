#pragma once

#include "alumni/core/endpoint.hpp"

#include <span>

namespace alumni::core {

[[nodiscard]] std::span<const EndpointSpec> endpoint_catalog();

}  // namespace alumni::core

