#pragma once

#include <cstdint>
#include <string>

struct Config {
    std::string ip = "127.0.0.1";
    std::uint16_t port = 8080;
};

Config loadConfigFromFile(const std::string& filePath);
bool loadConfig(int argc, char* argv[], Config& config);
