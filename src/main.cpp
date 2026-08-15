#include "alumni/app/application.hpp"
#include "alumni/config/config.hpp"

#include <exception>
#include <iostream>

// main() 是操作系统进入本程序的入口，也是启动阶段异常的最后一道边界。
int main() {
    try {
        // 调用顺序为：读取并校验环境配置 -> 直接初始化 Application -> 注册路由。
        // 这里保留完整命名空间，可以清楚看到类型分别来自 app 与 config 模块。
        alumni::app::Application application{alumni::config::Config::from_environment()};

        // run() 通常一直阻塞并处理 HTTP 请求。application 是当前作用域的局部对象，
        // 所以运行期间不会被析构，其内部 Crow 实例和捕获 this 的处理器也保持有效。
        application.run();

        // 服务正常停止后 run() 返回；随后局部对象按 RAII 自动析构，无需手写 delete。
        return 0;
    } catch (const std::exception& error) {
        // 配置校验、路由初始化或服务启动中抛出的标准异常都会到达这里。
        // 按 const 引用捕获可避免复制和对象切片，what() 提供具体错误原因。
        std::cerr << "fatal: " << error.what() << '\n';

        // 向标准错误流记录诊断，并用非零退出码告知脚本/操作系统启动失败。
        // 栈展开期间，已经构造成功的局部对象仍会被自动析构。
        return 1;
    }
}
