# 这个文件描述“怎样把源码变成可执行程序”。CMake 本身不负责编译，
# 它会为 Ninja、Visual Studio 等底层构建工具生成构建规则。
cmake_minimum_required(VERSION 3.20)

# project() 定义项目名、版本以及使用的编程语言。之后可以通过
# PROJECT_VERSION 等 CMake 变量读取这里的版本号。
project(XishanAlumniBackend VERSION 0.1.0 LANGUAGES CXX)

# 引入 CTest 支持。include(CTest) 还会提供 BUILD_TESTING 开关；默认开启时，
# 文件末尾会生成 endpoint_catalog_test 测试目标。
include(CTest)

# option() 创建布尔配置项；CACHE PATH 创建可由命令行 -D... 覆盖的缓存变量。
# 因此既可以构建完整 HTTP 服务，也可以在 Crow 不可用时只验证核心代码。
option(ALUMNI_BUILD_SERVER "Build the Crow HTTP server" ON)
set(ALUMNI_CROW_SOURCE_DIR "" CACHE PATH "Optional path to a Crow source checkout")
set(ALUMNI_ASIO_INCLUDE_DIR "" CACHE PATH "Optional path to standalone Asio headers")

# 项目统一使用标准 C++20，并关闭各编译器私有的语言扩展，尽量保证可移植性。
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
# compile_commands.json 记录每个源文件的实际编译命令，供 VS Code/clangd
# 提供代码补全、跳转和静态检查。
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# alumni_core 是“库目标”：它没有 main()，不能单独运行，但可被服务程序和测试复用。
# 把不依赖 Crow 的配置与端点目录放在这里，可以快速做离线构建和单元测试。
add_library(alumni_core
    src/config/config.cpp
    src/core/endpoint_catalog.cpp
)

# PUBLIC 表示该 include 路径和 C++20 要求会传递给所有链接 alumni_core 的目标。
# 所以测试和服务器都能用 #include "alumni/..."，不必重复配置。
target_include_directories(alumni_core PUBLIC include)
target_compile_features(alumni_core PUBLIC cxx_std_20)

if(ALUMNI_BUILD_SERVER)
    # 开发机若已把 Crow/Asio 源码放到约定目录，就自动采用；否则稍后查找已安装包。
    if(NOT ALUMNI_CROW_SOURCE_DIR AND EXISTS "${CMAKE_SOURCE_DIR}/.tools/deps/Crow-master/CMakeLists.txt")
        set(ALUMNI_CROW_SOURCE_DIR "${CMAKE_SOURCE_DIR}/.tools/deps/Crow-master")
    endif()
    if(NOT ALUMNI_ASIO_INCLUDE_DIR AND EXISTS "${CMAKE_SOURCE_DIR}/.tools/deps/asio-master/include/asio.hpp")
        set(ALUMNI_ASIO_INCLUDE_DIR "${CMAKE_SOURCE_DIR}/.tools/deps/asio-master/include")
    endif()

    if(ALUMNI_CROW_SOURCE_DIR)
        # 提前检查路径并给出明确错误，比等到编译阶段才报“找不到头文件”更容易排查。
        if(NOT EXISTS "${ALUMNI_CROW_SOURCE_DIR}/CMakeLists.txt")
            message(FATAL_ERROR "ALUMNI_CROW_SOURCE_DIR does not contain CMakeLists.txt")
        endif()
        if(NOT EXISTS "${ALUMNI_ASIO_INCLUDE_DIR}/asio.hpp")
            message(FATAL_ERROR "ALUMNI_ASIO_INCLUDE_DIR does not contain asio.hpp")
        endif()

        set(ASIO_INCLUDE_DIR "${ALUMNI_ASIO_INCLUDE_DIR}" CACHE PATH "Standalone Asio include directory" FORCE)
        set(CROW_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
        set(CROW_BUILD_TESTS OFF CACHE BOOL "" FORCE)
        set(CROW_INSTALL OFF CACHE BOOL "" FORCE)
        # 把 Crow 源码作为子项目加入；EXCLUDE_FROM_ALL 避免构建本项目不需要的 Crow 目标。
        add_subdirectory("${ALUMNI_CROW_SOURCE_DIR}" "${CMAKE_BINARY_DIR}/_deps/crow" EXCLUDE_FROM_ALL)
    else()
        # 没有本地源码时，要求包管理器或系统提供 Crow 的 CMake 配置。
        find_package(Crow CONFIG REQUIRED)
    endif()

    # 可执行目标必须包含恰好一个 main()。application.cpp 提供应用类的实现，
    # alumni_core 和 Crow::Crow 则通过链接提供其余实现与依赖信息。
    add_executable(xishan_alumni_server
        src/main.cpp
        src/app/application.cpp
    )

    target_link_libraries(xishan_alumni_server PRIVATE alumni_core Crow::Crow)
    if(WIN32)
        # Crow/Asio 在 Windows 上使用 Winsock；这两个是操作系统提供的网络库。
        target_link_libraries(xishan_alumni_server PRIVATE ws2_32 mswsock)
    endif()
endif()

# 不同编译器的警告选项写法不同。高警告级别能尽早发现隐式转换、遗漏分支等问题；
# /utf-8 还保证 MSVC 按 UTF-8 读取源码中的中文字符串与注释。
if(MSVC)
    target_compile_options(alumni_core PRIVATE /W4 /permissive- /utf-8)
    if(ALUMNI_BUILD_SERVER)
        target_compile_options(xishan_alumni_server PRIVATE /W4 /permissive- /utf-8)
    endif()
else()
    target_compile_options(alumni_core PRIVATE -Wall -Wextra -Wpedantic)
    if(ALUMNI_BUILD_SERVER)
        target_compile_options(xishan_alumni_server PRIVATE -Wall -Wextra -Wpedantic)
    endif()
endif()

if(BUILD_TESTING)
    # 测试也是普通可执行程序，只是由 add_test() 登记后可以统一用 ctest 运行。
    add_executable(endpoint_catalog_test tests/endpoint_catalog_test.cpp)
    target_link_libraries(endpoint_catalog_test PRIVATE alumni_core)
    add_test(NAME endpoint_catalog_test COMMAND endpoint_catalog_test)
endif()
