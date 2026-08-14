#include "alumni/app/application.hpp"
#include "alumni/config/config.hpp"

#include <exception>
#include <iostream>

int main() {
    try {
        alumni::app::Application application{alumni::config::Config::from_environment()};
        application.run();
        return 0;
    } catch (const std::exception& error) {
        std::cerr << "fatal: " << error.what() << '\n';
        return 1;
    }
}

