# 初学者源码阅读指南

这份指南帮助第一次接触 C++ 项目开发的读者，把仓库中的文件、编译过程和运行流程串成一条线。它不替代源码注释；遇到具体语法时，请回到对应文件阅读就地说明。

> 当前项目处于工程骨架阶段：`GET /health` 已实现，`API.md` 中的 90 个业务接口目前只是可追踪、默认拒绝访问的占位路由。阅读时不要把端点目录误认为完整业务实现。

## 1. 先建立三个基本概念

### 头文件与源文件

- `include/**/*.hpp` 主要声明“外部可以使用什么”，相当于模块的公开契约。
- `src/**/*.cpp` 主要定义“这些能力具体怎样完成”。每个 `.cpp` 会独立编译为目标文件，最后再由链接器组合成库或可执行程序。
- `#include` 是预处理阶段的文本包含。`#pragma once` 防止同一个头文件在一个编译单元内被重复包含。

因此，读一个模块时通常先看 `.hpp` 掌握边界，再看同名 `.cpp` 追踪实现。

### 构建目标

本项目的 [CMakeLists.txt](../CMakeLists.txt) 定义了三个目标：

```text
alumni_core（库目标；本项目默认构建为静态库）
├── config.cpp
└── endpoint_catalog.cpp

xishan_alumni_server（可执行程序）
├── main.cpp
├── application.cpp
├── alumni_core
└── Crow::Crow

endpoint_catalog_test（测试可执行程序）
├── endpoint_catalog_test.cpp
└── alumni_core
```

这种拆分让不依赖 Web 框架的代码可以同时供服务器和测试使用，也可以在没有 Crow 时单独编译验证。

### 依赖方向

当前代码的依赖关系很短：

```text
main
  └── app::Application
        ├── config::Config
        ├── core::endpoint_catalog()
        └── Crow

endpoint_catalog_test
  └── core::endpoint_catalog()
```

`core` 不引用 Crow，因此更容易独立测试。后续项目会继续让 HTTP、业务规则和存储实现分层；详细边界见 [ARCHITECTURE.md](ARCHITECTURE.md)。

## 2. 推荐阅读顺序

1. [endpoint.hpp](../include/alumni/core/endpoint.hpp)：从两个强类型枚举和一个简单结构体入手，理解一条 API 元数据由什么组成。
2. [endpoint_catalog.hpp](../include/alumni/core/endpoint_catalog.hpp) 与 [endpoint_catalog.cpp](../src/core/endpoint_catalog.cpp)：观察公开函数怎样隐藏内部数组，并学习 `constexpr`、`std::array`、`std::span` 和 `static_assert`。
3. [endpoint_catalog_test.cpp](../tests/endpoint_catalog_test.cpp)：看测试怎样验证数量、公开接口数、路由唯一性以及关键接口属性。
4. [config.hpp](../include/alumni/config/config.hpp) 与 [config.cpp](../src/config/config.cpp)：学习默认成员初始化、环境变量、函数模板、`std::from_chars`、范围校验和异常。
5. [application.hpp](../include/alumni/app/application.hpp) 与 [application.cpp](../src/app/application.cpp)：学习类的声明/定义、构造函数、lambda 捕获以及 Crow 的路由和响应对象。
6. [main.cpp](../src/main.cpp)：最后阅读程序入口，串起配置加载、对象构造、服务器运行和顶层异常处理。
7. [CMakeLists.txt](../CMakeLists.txt)：回头看上述源文件如何组成库、服务器和测试目标。

这个顺序是从“纯数据 → 纯逻辑 → 框架集成 → 进程入口”逐步增加复杂度。

## 3. 一次启动发生了什么

```text
操作系统调用 main()
    ↓
Config::from_environment() 读取并校验运行配置
    ↓
构造 Application，保存配置并注册所有路由
    ↓
Application::run() 配置 Crow 的地址、端口和线程数
    ↓
Crow 进入事件循环，等待 HTTP 请求
    ↓
进程收到停止信号，run() 返回，局部对象按作用域自动析构
```

`main()` 外层的 `try/catch` 是进程级异常边界。配置值非法等启动错误会变成错误日志和非零退出码，而不是未经说明地终止。

## 4. 一次 HTTP 请求怎样流动

健康检查走专用处理器：

```text
GET /health → Crow 路由匹配 → lambda 构造 JSON → HTTP 200
```

业务端点目前走统一占位处理器：

```text
/api/* 请求
    ↓
由 EndpointSpec 决定 HTTP 方法、路径和粗粒度访问级别
    ↓
公开端点 → 501（业务尚未实现）
受保护端点且无 Bearer 外形 → 401（请先登录）
受保护端点且有 Bearer 外形 → 401（会话服务尚未实现）
```

这里只检查请求头的语法外形，并没有认证用户。继续返回 401 是刻意的 fail-closed 设计：安全能力未完成时默认拒绝，而不是临时放行。

## 5. 阅读时值得留意的 C++ 特性

| 特性 | 出现位置 | 阅读重点 |
|---|---|---|
| `namespace` | 所有模块 | 避免同名符号冲突，并表达模块归属 |
| `enum class` | `endpoint.hpp` | 枚举值有作用域且不会随意隐式转成整数 |
| `std::string_view` | 端点元数据、配置解析 | 只借用字符，不拥有内存；必须关注被借用数据的寿命 |
| `std::span` | 端点目录返回值 | 只暴露连续数据的只读视图，避免复制和暴露具体容器类型 |
| `constexpr` / `static_assert` | 端点目录 | 尽量在编译期创建数据并检查不变量 |
| 函数模板 | 数值配置解析 | 一套解析逻辑复用于端口和线程数等不同整数类型 |
| 结构化绑定 | `std::from_chars` 的结果 | 一次把返回对象拆成多个有意义的名字 |
| `explicit` | `Application` 构造函数 | 禁止 `Config` 被意外隐式转换成 `Application` |
| `[[nodiscard]]` | 返回状态/视图的函数 | 提醒调用者不要无意忽略有意义的返回值 |
| `std::move` | 配置传入应用时 | 把字符串等资源的所有权转移给成员，减少不必要复制 |
| lambda 捕获 | Crow 路由 | 处理器如何访问 `this`，以及为何按值保存端点元数据 |
| 范围算法 | 测试 | 用 `std::ranges::count_if/find_if` 表达“查找什么” |
| RAII 与作用域 | `main()` | 局部对象在离开作用域时自动析构，资源跟随对象生命周期 |

## 6. 编译、链接和测试分别检查什么

- 配置阶段：`cmake` 检查工具链和依赖，并生成 Ninja 等构建规则。
- 编译阶段：编译器逐个处理 `.cpp`，检查语法、类型以及当前编译单元能看到的声明。
- 链接阶段：链接器把目标文件和库组合起来；“声明存在但找不到定义”通常在这里报错。
- 测试阶段：`ctest` 运行已登记的测试程序，检查编译器无法证明的运行时行为。

常用验证命令见 [DEVELOPMENT.md](DEVELOPMENT.md)。只修改注释理论上不会改变程序，但仍应构建和测试，因为注释符号写错也可能意外吞掉代码。

## 7. 适合边读边做的小练习

1. 给 `Config` 临时增加一个有默认值的字符串字段，沿着声明、环境读取和健康检查观察它如何流动；练习后再撤销。
2. 在端点测试里按 `module` 统计数量，体会 `std::ranges::count_if` 和 lambda。
3. 为 `/learning` 注册一个只返回固定 JSON 的路由，观察“声明路由—构造响应—构建—请求验证”的闭环。
4. 把一个非法 `PORT` 写入当前终端环境，运行程序并追踪异常如何从 `parse_number()` 传到 `main()`。
5. 在断点调试器中依次停在 `main()`、`Application` 构造函数、`register_routes()` 和健康检查 lambda，观察调用栈与对象成员。

完成这些练习后，再按 [ROADMAP.md](ROADMAP.md) 的 M1 阅读或实现第一个真实业务切片，会比直接从 90 个接口中任选一个更容易建立完整的项目开发认识。
