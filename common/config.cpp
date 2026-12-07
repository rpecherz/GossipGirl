#include "config.hpp"

#include <fstream>
#include <iostream>
#include <stdexcept>
#include <string>

#include "../third_party/nlohmann/json.hpp"

namespace {

constexpr const char* DEFAULT_CONFIG_PATH = "config.json";

std::uint16_t toPort(long long value) {
    if (value < 1 || value > 65535) {
        throw std::runtime_error("Numer portu poza zakresem 1-65535: " + std::to_string(value));
    }
    return static_cast<std::uint16_t>(value);
}

}  // namespace

Config loadConfigFromFile(const std::string& filePath) {
    std::ifstream file(filePath);
    if (!file.is_open()) {
        throw std::runtime_error("Nie mozna otworzyc pliku konfiguracyjnego: " + filePath);
    }

    nlohmann::json data;
    file >> data;
    if (!data.is_object()) {
        throw std::runtime_error("Plik konfiguracyjny musi zawierac obiekt JSON: " + filePath);
    }

    Config config;
    config.ip = data.value("ip", config.ip);
    if (data.contains("port")) {
        if (!data["port"].is_number_integer()) {
            throw std::runtime_error("Niepoprawny numer portu w pliku: " + filePath);
        }
        config.port = toPort(data["port"].get<long long>());
    }
    return config;
}

bool loadConfig(int argc, char* argv[], Config& config) {
    try {
        std::string configPath, ip, port;
        for (int i = 1; i < argc; ++i) {
            const std::string arg = argv[i];
            std::string* target = (arg == "-c" || arg == "--config") ? &configPath
                                : (arg == "-i" || arg == "--ip")     ? &ip
                                : (arg == "-p" || arg == "--port")   ? &port
                                                                     : nullptr;
            if (target == nullptr) {
                throw std::runtime_error("Nieznany argument: " + arg);
            }
            if (i + 1 >= argc || argv[i + 1][0] == '\0') {
                throw std::runtime_error("Brak wartosci dla opcji: " + arg);
            }
            *target = argv[++i];
        }

        if (!configPath.empty()) {
            config = loadConfigFromFile(configPath);
        } else if (std::ifstream(DEFAULT_CONFIG_PATH).good()) {
            config = loadConfigFromFile(DEFAULT_CONFIG_PATH);
        } else {
            config = Config();
        }
        if (!ip.empty()) {
            config.ip = ip;
        }
        if (!port.empty()) {
            std::size_t pos = 0;
            const long long value = std::stoll(port, &pos);
            if (pos != port.size()) {
                throw std::runtime_error("Niepoprawny numer portu: " + port);
            }
            config.port = toPort(value);
        }
        return true;
    } catch (const std::exception& e) {
        std::cerr << e.what() << "\n";
        return false;
    }
}
