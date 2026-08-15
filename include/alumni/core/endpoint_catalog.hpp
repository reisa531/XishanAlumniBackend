#pragma once

#include "alumni/core/endpoint.hpp"

#include <span>

namespace alumni::core {

// 返回整个 API 目录的只读“视图”。
// std::span 类似“指针 + 元素个数”：它不复制、不拥有底层 EndpointSpec 数组，调用方可遍历
// 但不能修改元素（const EndpointSpec）。底层目录具有程序级生命周期，因此返回后仍然有效。
// [[nodiscard]] 提醒调用方：若取得目录却立刻丢弃返回值，很可能是遗漏了实际处理。
[[nodiscard]] std::span<const EndpointSpec> endpoint_catalog();

}  // namespace alumni::core
