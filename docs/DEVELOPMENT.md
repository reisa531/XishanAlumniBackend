# 开发指南

## 1. 工具链

- CMake 3.20 或更高版本；
- Ninja；
- MSVC 2022、Clang 16+ 或 GCC 12+；
- vcpkg（manifest 模式）；
- 当前依赖：Crow。

Windows 示例：

```powershell
$env:VCPKG_ROOT = "C:/dev/vcpkg"
cmake --preset default "-DCMAKE_TOOLCHAIN_FILE=$env:VCPKG_ROOT/scripts/buildsystems/vcpkg.cmake"
cmake --build --preset default
ctest --preset default
```

Release 构建：

```powershell
cmake --preset release "-DCMAKE_TOOLCHAIN_FILE=$env:VCPKG_ROOT/scripts/buildsystems/vcpkg.cmake"
cmake --build --preset release
```

如果 Crow 已由系统包管理器提供，可省略 vcpkg toolchain 参数，但必须能让 `find_package(Crow CONFIG REQUIRED)` 找到 `Crow::Crow`。

也可以直接提供 Crow 源码和 standalone Asio 头文件，不经过 vcpkg：

```powershell
cmake -S . -B build/mingw -G Ninja `
  -DALUMNI_CROW_SOURCE_DIR=C:/deps/Crow `
  -DALUMNI_ASIO_INCLUDE_DIR=C:/deps/asio/include
cmake --build build/mingw
```

若源码位于 `.tools/deps/Crow-master` 和 `.tools/deps/asio-master/include`，CMake 会自动识别。`.tools/` 不会提交到仓库。

本项目已在 Windows + MinGW GCC 16.1.0 + CMake 3.20 + Ninja 1.10.2 下完成首次构建和试运行。该环境使用的命令为：

```powershell
$env:Path = "D:/Program Files/mingw64/bin;" + $env:Path
cmake -S . -B build/mingw -G Ninja `
  -DBUILD_TESTING=ON `
  -DCMAKE_CXX_COMPILER="D:/Program Files/mingw64/bin/g++.exe"
cmake --build build/mingw
ctest --test-dir build/mingw --output-on-failure
./build/mingw/xishan_alumni_server.exe
```

运行 MinGW 构建的程序时，`D:/Program Files/mingw64/bin` 必须在 `PATH` 中，否则 Windows 会因找不到 GCC 运行库而以 `0xC0000135` 退出。

当外部依赖暂时不可用时，可以只构建与 Crow 无关的核心库和测试：

```powershell
cmake -S . -B build/offline -G Ninja -DALUMNI_BUILD_SERVER=OFF -DBUILD_TESTING=ON
cmake --build build/offline
ctest --test-dir build/offline --output-on-failure
```

`ALUMNI_BUILD_SERVER` 默认是 `ON`。关闭它只用于验证核心代码，不能视为 HTTP 服务已经完成编译。

## 2. 配置

应用直接从环境读取：

| 变量 | 默认值 | 说明 |
|---|---|---|
| `APP_HOST` | `0.0.0.0` | 监听地址 |
| `PORT` | `3000` | 1～65535 |
| `APP_THREADS` | 硬件并发数 | 1～256 |
| `APP_ENV` | `development` | 环境标识 |
| `APP_DATA_DIR` | `data` | 后续数据库迁移/开发数据目录 |
| `APP_UPLOAD_DIR` | `uploads` | 后续本地上传适配器目录 |

无效数值会使进程启动失败并输出明确错误。不要把密钥、数据库密码、token 或初始管理员密码提交到仓库。

## 3. 本地验证

启动后：

```powershell
Invoke-RestMethod http://localhost:3000/health
```

预期：

```json
{"status":"ok","service":"xishan-alumni-backend","version":"0.1.0","environment":"development"}
```

端点目录测试不启动网络服务，主要防止接口遗漏和方法/路径重复。后续测试分三层：

1. 领域单元测试：纯 C++，不访问数据库和网络；
2. 仓储/用例集成测试：使用临时 PostgreSQL；
3. HTTP 契约测试：启动随机端口服务，对照 `API.md` 校验请求和响应。

## 4. 编码约定

- 业务代码不得直接读取环境变量；统一通过 `Config` 注入。
- 时间、ID、密码散列、文件和推送都以接口注入，测试不依赖真实系统状态。
- 控制器只做协议转换与调用用例；权限和状态转换放在应用/领域层。
- 所有写入由应用用例声明事务边界。
- 新接口先加入/更新端点目录和契约测试，再实现控制器。
- API 错误对用户返回稳定中文文案；内部诊断写结构化日志并带请求 ID。

## 5. 当前环境说明

若机器上尚未安装 CMake、Ninja 和 vcpkg，只能执行源文件与 API 目录的静态一致性检查，不能据此声称项目已经通过编译。安装工具链后应把 configure、build 和 ctest 纳入 CI。
