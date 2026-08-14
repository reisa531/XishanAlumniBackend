#include "alumni/config/config.hpp"

#include <charconv>
#include <cstdlib>
#include <limits>
#include <stdexcept>
#include <string_view>
#include <thread>
#include <utility>

namespace alumni::config {
namespace {

[[nodiscard]] std::string environment_or(const char* name, std::string fallback) {
    const char* value = std::getenv(name);
    return value == nullptr || *value == '\0' ? std::move(fallback) : std::string{value};
}

template <typename T>
[[nodiscard]] T parse_number(const char* name, T fallback, T minimum, T maximum) {
    const char* raw = std::getenv(name);
    if (raw == nullptr || *raw == '\0') {
        return fallback;
    }

    T value{};
    const std::string_view input{raw};
    const auto [end, error] = std::from_chars(input.data(), input.data() + input.size(), value);
    if (error != std::errc{} || end != input.data() + input.size() || value < minimum || value > maximum) {
        throw std::runtime_error(std::string{name} + " contains an invalid number");
    }
    return value;
}

}  // namespace

Config Config::from_environment() {
    Config config;
    config.host = environment_or("APP_HOST", config.host);
    config.port = parse_number<std::uint16_t>("PORT", config.port, 1, std::numeric_limits<std::uint16_t>::max());

    const auto detected_threads = std::thread::hardware_concurrency();
    const auto default_threads = detected_threads == 0 ? config.threads : detected_threads;
    config.threads = parse_number<unsigned int>("APP_THREADS", default_threads, 1, 256);

    config.environment = environment_or("APP_ENV", config.environment);
    config.data_dir = environment_or("APP_DATA_DIR", config.data_dir.string());
    config.upload_dir = environment_or("APP_UPLOAD_DIR", config.upload_dir.string());
    return config;
}

}  // namespace alumni::config
