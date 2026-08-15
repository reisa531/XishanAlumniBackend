#pragma once

#include <string_view>

namespace alumni::core {

// enum class 是“强类型枚举”：枚举值位于 HttpMethod 作用域内，调用方需写成
// HttpMethod::get，且它不会被隐式转换成整数，从而减少传错参数的机会。
// 目录目前只登记项目实际使用的两种 HTTP 方法；后续若支持 PUT/DELETE，可在此扩展。
enum class HttpMethod { get, post };

// 端点所需的粗粒度访问级别。这些值是协议元数据，并不代替真正的鉴权/授权逻辑：
// 例如 conditional 还需要根据“当前用户 + 目标资源”执行更细的业务策略。
enum class Access {
    public_access,  // 无需登录即可访问。
    authenticated, // 需要有效登录会话。
    member,        // 需要是相关班级/社区的成员。
    visitor,       // 需要具备相关资源的访客身份。
    class_admin,   // 需要是相关班级的管理员。
    creator,       // 需要是相关资源的创建者。
    super_admin,   // 需要站点超级管理员权限。
    conditional    // 权限取决于资源可见性、归属关系等上下文。
};

// 一个 API 端点的只读描述模型。
//
// 这是“聚合类型”（没有自定义构造函数等），因此可以按成员声明顺序使用
// EndpointSpec{...} 直接初始化。std::string_view 只保存字符地址和长度，并不拥有字符串；
// 本项目用生命周期覆盖整个程序的字符串字面量初始化它们，因而不会产生悬空引用。
struct EndpointSpec {
    HttpMethod method;         // HTTP 请求方法。
    std::string_view path;     // 不含查询参数的路由路径。
    Access access;             // 进入该端点前所需的访问级别。
    std::string_view module;   // 业务模块名，便于分类、统计和生成文档。
    std::string_view summary;  // 面向开发者的简短用途说明。
};

}  // namespace alumni::core
