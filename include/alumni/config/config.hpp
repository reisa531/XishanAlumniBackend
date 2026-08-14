#pragma once

#include <cstdint>
#include <filesystem>
#include <string>

namespace alumni::config {

struct Config {
    std::string host{"0.0.0.0"};
    std::uint16_t port{3000};
    unsigned int threads{4};
    std::string environment{"development"};
    std::filesystem::path data_dir{"data"};
    std::filesystem::path upload_dir{"uploads"};

    [[nodiscard]] static Config from_environment();
};

}  // namespace alumni::config

