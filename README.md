# 锡山高中同学录后端

基于 C++20 与 [Crow](https://crowcpp.org/) 的锡山高中同学录后端重写项目。

本项目依据 [API.md](API.md) 中记录的原 JavaScript 服务行为建立兼容基线。当前阶段已经完成工程骨架、90 个 API 的声明式路由目录、运行配置、统一错误响应、健康检查和首次 MinGW 编译试运行，接下来将按照业务模块逐步补充数据库、身份认证、权限策略和具体业务逻辑。

> 当前版本是可编译、可启动的后端框架，不是完整业务服务。请先阅读“当前实现状态”。

如果你是第一次阅读 C++ 项目，可以按 [初学者源码阅读指南](docs/CODE_READING_GUIDE.md) 的顺序，从纯数据模型逐步读到 Crow 请求处理和 CMake 构建过程。

## 功能与技术概览

- C++20；
- Crow HTTP 框架；
- standalone Asio 网络运行时；
- CMake 3.20+ 与 Ninja 构建；
- vcpkg manifest 或本地 Crow/Asio 源码两种依赖方式；
- 声明式维护 90 个兼容 API 的方法、路径、模块和访问级别；
- 统一 JSON 错误响应与未知路由处理；
- 环境变量配置；
- CTest 契约测试；
- GitHub Actions 构建入口；
- 为领域层、应用层、仓储和 PostgreSQL 迁移预留清晰边界。

已经验证的本地工具链：

| 工具 | 验证版本 |
|---|---|
| MinGW GCC | 16.1.0 |
| CMake | 3.20 |
| Ninja | 1.10.2 |
| C++ 标准 | C++20 |

## 当前实现状态

`API.md` 中的 90 个业务接口已经全部登记在端点目录中，但尚未实现真实业务：

| 请求类型 | 当前行为 |
|---|---|
| `GET /health` | 返回 200 和服务状态，已实现 |
| `POST /api/register`、`POST /api/login` | 返回 501 `接口尚未实现` |
| 其他 `/api/*` 未提供 Bearer Token | 返回 401 `请先登录` |
| 其他 `/api/*` 提供任意 Bearer Token | 返回 401 `会话服务尚未实现` |
| 未知 `/api/*` 路径 | 返回 404 `接口不存在` |

受保护接口在 Session 仓储完成前保持 fail-closed，不会因为处于开发阶段而跳过鉴权。详细进度见 [API 实施状态](docs/API_IMPLEMENTATION_STATUS.md)。

## 项目结构

```text
XishanAlumniBackend/
├─ .github/
│  └─ workflows/ci.yml              GitHub Actions 构建与测试
├─ .vscode/
│  └─ c_cpp_properties.json         VS Code/MinGW IntelliSense 配置
├─ docs/
│  ├─ ARCHITECTURE.md               分层架构、数据与安全设计
│  ├─ API_IMPLEMENTATION_STATUS.md  API 模块数量和迁移状态
│  ├─ DEVELOPMENT.md                完整开发、构建和测试约定
│  └─ ROADMAP.md                    M0～M6 迁移路线图
├─ include/alumni/
│  ├─ app/application.hpp           Crow 应用组合根声明
│  ├─ config/config.hpp             运行配置结构与加载入口
│  └─ core/
│     ├─ endpoint.hpp               HTTP 方法、访问级别和端点结构
│     └─ endpoint_catalog.hpp       端点目录查询接口
├─ src/
│  ├─ app/application.cpp           路由注册、健康检查和占位处理器
│  ├─ config/config.cpp             环境变量读取与数值校验
│  ├─ core/endpoint_catalog.cpp     90 个 API 的声明式目录
│  └─ main.cpp                      进程入口和顶层异常处理
├─ tests/
│  └─ endpoint_catalog_test.cpp     数量、公开接口和路由唯一性测试
├─ .env.example                     环境变量模板，不包含密钥
├─ .gitignore                       构建、运行数据和本地工具忽略规则
├─ API.md                           旧服务实际 API 契约
├─ CMakeLists.txt                   目标、依赖、编译选项和测试定义
├─ CMakePresets.json                Debug/Release CMake presets
├─ vcpkg.json                       Crow 依赖 manifest
├─ LICENSE                          GNU GPL v3
└─ README.md                        项目入口文档
```

本地生成但不会提交的目录：

| 目录 | 用途 |
|---|---|
| `.tools/` | 项目本地 vcpkg、Crow、Asio 等开发工具和依赖源码 |
| `build/` | CMake 构建树和可执行文件 |
| `vcpkg_installed/` | vcpkg manifest 安装结果 |
| `data/` | 后续本地数据或数据库迁移数据 |
| `uploads/` | 后续本地文件存储适配器目录 |

## 架构概述

当前请求流程如下：

```text
HTTP request
    ↓
Crow Application
    ↓
Endpoint Catalog + access metadata
    ↓
Placeholder handler / JSON response
```

业务实现完成后将演进为：

```text
Crow route / middleware
    ↓
Controller + DTO validation
    ↓
Application use case + transaction
    ↓
Domain model + permission policy
    ↓
Repository interface
    ↓
PostgreSQL / file store / Web Push adapter
```

核心规则不依赖 Crow 和数据库，HTTP 层只负责协议转换。完整设计参见 [架构设计](docs/ARCHITECTURE.md)。

## 编译准备

### 必要工具

- 支持 C++20 的编译器；Windows 已验证 MinGW GCC 16.1；
- CMake 3.20 或更高版本；
- Ninja；
- Crow 和 standalone Asio，或可用的 vcpkg。

确认工具：

```powershell
g++ --version
cmake --version
ninja --version
```

如果刚修改了 Windows 系统 `PATH`，需要重新启动 VS Code 或终端。本项目使用 MinGW 构建时，不要混用 MSVC ABI 的 Crow 依赖。

## 编译方式一：使用 vcpkg

这是适合干净环境和 CI 的依赖管理方式。首次使用时获取并引导 vcpkg：

```powershell
git clone https://github.com/microsoft/vcpkg.git C:/dev/vcpkg
& C:/dev/vcpkg/bootstrap-vcpkg.bat -disableMetrics
```

然后设置当前终端环境：

```powershell
$env:VCPKG_ROOT = "C:/dev/vcpkg"
$env:Path = "D:/Program Files/mingw64/bin;$env:Path"
```

使用 MinGW 配置 Debug 构建：

```powershell
cmake --preset default `
  "-DCMAKE_TOOLCHAIN_FILE=$env:VCPKG_ROOT/scripts/buildsystems/vcpkg.cmake" `
  "-DVCPKG_TARGET_TRIPLET=x64-mingw-dynamic" `
  "-DCMAKE_CXX_COMPILER=D:/Program Files/mingw64/bin/g++.exe"

cmake --build --preset default
ctest --preset default
```

产物默认位于：

```text
build/default/xishan_alumni_server.exe
build/default/endpoint_catalog_test.exe
```

如果使用 MSVC，应使用对应的 `x64-windows` triplet，并移除 `CMAKE_CXX_COMPILER` 的 MinGW 设置。

## 编译方式二：使用本地 Crow/Asio 源码

这是本项目首次 MinGW 编译实际采用并验证通过的方式。

可以直接克隆官方源码到默认位置：

```powershell
New-Item -ItemType Directory -Force .tools/deps | Out-Null
git clone --depth 1 https://github.com/CrowCpp/Crow.git .tools/deps/Crow-master
git clone --depth 1 https://github.com/chriskohlhoff/asio.git .tools/deps/asio-master
```

最终目录应为：

```text
.tools/deps/Crow-master/CMakeLists.txt
.tools/deps/Crow-master/include/crow.h
.tools/deps/asio-master/include/asio.hpp
```

CMake 会自动检测这些路径：

```powershell
$env:Path = "D:/Program Files/mingw64/bin;$env:Path"

cmake -S . -B build/mingw -G Ninja `
  -DBUILD_TESTING=ON `
  "-DCMAKE_CXX_COMPILER=D:/Program Files/mingw64/bin/g++.exe"

cmake --build build/mingw
ctest --test-dir build/mingw --output-on-failure
```

若依赖不在默认位置，显式指定：

```powershell
cmake -S . -B build/mingw -G Ninja `
  "-DALUMNI_CROW_SOURCE_DIR=C:/deps/Crow" `
  "-DALUMNI_ASIO_INCLUDE_DIR=C:/deps/asio/include" `
  "-DCMAKE_CXX_COMPILER=D:/Program Files/mingw64/bin/g++.exe"
```

成功后生成：

```text
build/mingw/xishan_alumni_server.exe
build/mingw/endpoint_catalog_test.exe
build/mingw/compile_commands.json
```

## 仅编译核心代码

外部依赖不可用时，可以关闭 Crow 服务器目标，只验证配置、端点目录和测试：

```powershell
cmake -S . -B build/offline -G Ninja `
  -DALUMNI_BUILD_SERVER=OFF `
  -DBUILD_TESTING=ON `
  "-DCMAKE_CXX_COMPILER=D:/Program Files/mingw64/bin/g++.exe"

cmake --build build/offline
ctest --test-dir build/offline --output-on-failure
```

该方式不会生成 `xishan_alumni_server.exe`，不能视为 HTTP 服务编译成功。

## 配置

应用直接读取进程环境变量：

| 变量 | 默认值 | 作用 |
|---|---|---|
| `APP_HOST` | `0.0.0.0` | Crow 监听地址 |
| `PORT` | `3000` | HTTP 端口，范围 1～65535 |
| `APP_THREADS` | 硬件并发数 | Crow 工作线程数，范围 1～256 |
| `APP_ENV` | `development` | 返回在健康检查中的环境标识 |
| `APP_DATA_DIR` | `data` | 后续持久化/迁移数据目录 |
| `APP_UPLOAD_DIR` | `uploads` | 后续本地上传目录 |

[.env.example](.env.example) 是配置模板，但程序当前不会自动加载 `.env`。需要在启动前把变量写入当前进程环境，例如：

```powershell
$env:APP_HOST = "127.0.0.1"
$env:PORT = "3000"
$env:APP_THREADS = "4"
$env:APP_ENV = "development"
```

无效端口或线程数会在启动阶段抛出配置错误，进程以非零状态退出。

## 启动服务

MinGW 构建：

```powershell
$env:Path = "D:/Program Files/mingw64/bin;$env:Path"
./build/mingw/xishan_alumni_server.exe
```

vcpkg preset 构建：

```powershell
./build/default/xishan_alumni_server.exe
```

启动日志示例：

```text
Crow/master server is running at http://0.0.0.0:3000
```

按 `Ctrl+C` 停止服务。

## 运行验证

健康检查：

```powershell
Invoke-RestMethod http://127.0.0.1:3000/health
```

预期响应：

```json
{
  "environment": "development",
  "version": "0.1.0",
  "service": "xishan-alumni-backend",
  "status": "ok"
}
```

验证公开占位接口：

```powershell
curl.exe -i -X POST http://127.0.0.1:3000/api/register `
  -H "Content-Type: application/json" `
  -d "{}"
```

预期状态为 `501 Not Implemented`。

验证鉴权保护：

```powershell
curl.exe -i http://127.0.0.1:3000/api/me
```

预期状态为 `401 Unauthorized`，响应为 `{"error":"请先登录"}`。

## 测试

```powershell
ctest --test-dir build/mingw --output-on-failure
```

当前 `endpoint_catalog_test` 验证：

- API 目录恰好包含 90 个端点；
- 只有注册和登录是公开接口；
- 不存在重复的“HTTP 方法 + 路径”；
- 原始文件上传端点存在且要求登录。

新增接口或修改路径时，必须同步更新 `API.md`、端点目录和测试。

## CMake 选项

| 选项 | 默认值 | 说明 |
|---|---:|---|
| `ALUMNI_BUILD_SERVER` | `ON` | 是否构建 Crow HTTP 服务 |
| `ALUMNI_CROW_SOURCE_DIR` | 空 | 本地 Crow 源码根目录 |
| `ALUMNI_ASIO_INCLUDE_DIR` | 空 | 包含 `asio.hpp` 的目录 |
| `BUILD_TESTING` | `ON` | 是否构建并注册 CTest 测试 |
| `CMAKE_BUILD_TYPE` | 视 preset/生成器 | `Debug` 或 `Release` |

项目会始终生成 `compile_commands.json`，供 VS Code、clangd 和静态分析工具使用。

## 常见问题

### `g++`、`cmake` 或 `ninja` 无法识别

确认安装目录已加入系统 `PATH`，然后重启 IDE/终端。只修改系统环境变量不会自动刷新已经打开的终端进程。

### 启动时退出码为 `0xC0000135`

Windows 找不到 MinGW 运行库。启动前执行：

```powershell
$env:Path = "D:/Program Files/mingw64/bin;$env:Path"
```

### CMake 报告 `CrowConfig.cmake` 不存在

说明 vcpkg toolchain 没有生效，或本地 Crow/Asio 路径未配置。检查 `VCPKG_ROOT`，或者设置 `ALUMNI_CROW_SOURCE_DIR` 和 `ALUMNI_ASIO_INCLUDE_DIR`。

### CMake 报告 `Invalid character escape '\P'`

旧版 Windows CMake 可能错误处理带空格的反斜杠路径。把编译器路径写为正斜杠：

```text
D:/Program Files/mingw64/bin/g++.exe
```

### 端口 3000 已被占用

换用其他端口：

```powershell
$env:PORT = "3001"
./build/mingw/xishan_alumni_server.exe
```

## 文档导航

- [API.md](API.md)：原服务的实际 API 契约和兼容基线；
- [架构设计](docs/ARCHITECTURE.md)：分层、组件边界、安全和持久化方案；
- [迁移路线图](docs/ROADMAP.md)：后续业务实现顺序和验收条件；
- [API 实施状态](docs/API_IMPLEMENTATION_STATUS.md)：模块覆盖和当前完成度；
- [开发指南](docs/DEVELOPMENT.md)：更详细的构建、配置与编码约定。

## 下一步计划

下一里程碑是 M1“HTTP 基础设施与身份”：

1. 统一 JSON 请求解析、1 MiB 限制、DTO 校验和异常映射；
2. PostgreSQL 连接池、迁移和事务抽象；
3. Argon2id 密码派生和安全 Session token；
4. 注册、登录、退出、`/api/me` 等 8 个身份接口；
5. 登录/注册限流与审计日志；
6. 字段级 HTTP 契约测试。

## License

本项目使用 [GNU General Public License v3.0](LICENSE)。
