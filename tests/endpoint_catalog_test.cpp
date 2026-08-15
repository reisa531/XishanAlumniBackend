#include "alumni/core/endpoint_catalog.hpp"

#include <algorithm>
#include <cassert>
#include <set>
#include <string>

// 这是一个无需测试框架的最小单元测试程序：CMake/CTest 运行该可执行文件，
// 所有 assert 都通过时 main 返回 0；任一断言失败时程序异常终止，CTest 将其判为失败。
// 注意：定义 NDEBUG 会关闭标准 assert，因此测试构建不应启用该宏。
int main() {
    // Arrange（准备）：取得 span 的副本；复制的只是视图，不是底层 90 条端点数据。
    const auto endpoints = alumni::core::endpoint_catalog();

    // Assert（断言）：协议基线应包含 90 个端点。
    assert(endpoints.size() == 90);

    // Act（执行）：ranges 算法直接接受 span。lambda 通过 const 引用读取每个元素，
    // 避免复制 EndpointSpec；auto 让编译器推导出确切的元素类型。
    const auto public_count = std::ranges::count_if(endpoints, [](const auto& endpoint) {
        return endpoint.access == alumni::core::Access::public_access;
    });

    // Assert：当前只有注册和登录两个公开端点，其他接口至少需要进一步鉴权。
    assert(public_count == 2);

    // Arrange + Act：set 只保留唯一键。路由身份由“HTTP 方法 + 路径”共同组成，
    // 因此 GET /api/posts 和 POST /api/posts 可以同时存在，但完全相同的方法与路径不可重复。
    std::set<std::string> route_keys;
    for (const auto& endpoint : endpoints) {
        // 条件运算符根据枚举生成可读的方法前缀；std::string 接管拼接后字符的所有权。
        const char* method = endpoint.method == alumni::core::HttpMethod::get ? "GET " : "POST ";

        // emplace 原地尝试插入，并返回 {迭代器, 是否成功插入}；second 为 false 表示键已存在。
        assert(route_keys.emplace(std::string{method} + std::string{endpoint.path}).second);
    }

    // Act：find_if 返回指向匹配元素的迭代器；找不到时返回 endpoints.end() 哨兵。
    const auto upload = std::ranges::find_if(endpoints, [](const auto& endpoint) {
        return endpoint.path == "/api/upload";
    });

    // Assert：必须先确认迭代器有效，随后才能用 -> 访问其指向的 EndpointSpec 成员。
    assert(upload != endpoints.end());
    assert(upload->method == alumni::core::HttpMethod::post);
    assert(upload->access == alumni::core::Access::authenticated);
}
