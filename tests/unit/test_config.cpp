#include <doctest/doctest.h>

#include <cstdio>
#include <exception>
#include <fstream>
#include <string>
#include <vector>

#include "config.hpp"

namespace {

class TempFile {
public:
    TempFile(const std::string& name, const std::string& content) : path_(name) {
        std::ofstream out(path_, std::ios::binary);
        REQUIRE(out.is_open());
        out << content;
    }

    ~TempFile() {
        std::remove(path_.c_str());
    }

    TempFile(const TempFile&) = delete;
    TempFile& operator=(const TempFile&) = delete;

    const std::string& path() const { return path_; }

private:
    std::string path_;
};

bool runLoadConfig(const std::vector<std::string>& args, Config& config) {
    std::vector<std::string> storage = args;
    std::vector<char*> argv;
    argv.reserve(storage.size());
    for (auto& s : storage) {
        argv.push_back(&s[0]);
    }
    return loadConfig(static_cast<int>(argv.size()), argv.data(), config);
}

} // namespace

TEST_CASE("loadConfigFromFile loads valid JSON and applies defaults") {
    SUBCASE("explicit ip and port") {
        TempFile file("test_cfg_valid.json", "{\"ip\":\"10.0.0.5\",\"port\":9090}");
        const Config cfg = loadConfigFromFile(file.path());
        CHECK(cfg.ip == "10.0.0.5");
        CHECK(cfg.port == 9090);
    }

    SUBCASE("empty object uses defaults") {
        TempFile file("test_cfg_defaults.json", "{}");
        const Config cfg = loadConfigFromFile(file.path());
        CHECK(cfg.ip == "127.0.0.1");
        CHECK(cfg.port == 8080);
    }
}

TEST_CASE("loadConfigFromFile rejects invalid files and values") {
    SUBCASE("missing file") {
        CHECK_THROWS_AS(
            loadConfigFromFile("definitely_missing_config_12345.json"),
            const std::exception&);
    }

    SUBCASE("non-object JSON") {
        TempFile file("test_cfg_array.json", "[1, 2, 3]");
        CHECK_THROWS_AS(loadConfigFromFile(file.path()), const std::exception&);
    }

    SUBCASE("non-integer port") {
        TempFile file("test_cfg_bad_port_type.json", "{\"port\":\"8080\"}");
        CHECK_THROWS_AS(loadConfigFromFile(file.path()), const std::exception&);
    }

    SUBCASE("out-of-range ports") {
        TempFile zero("test_cfg_port_zero.json", "{\"port\":0}");
        CHECK_THROWS_AS(loadConfigFromFile(zero.path()), const std::exception&);

        TempFile too_high("test_cfg_port_high.json", "{\"port\":65536}");
        CHECK_THROWS_AS(loadConfigFromFile(too_high.path()), const std::exception&);
    }
}

TEST_CASE("loadConfig parses CLI arguments and overrides config file") {
    TempFile file("test_cfg_cli.json", "{\"ip\":\"192.168.1.10\",\"port\":7000}");

    SUBCASE("config file only") {
        Config cfg;
        REQUIRE(runLoadConfig({"prog", "-c", file.path()}, cfg));
        CHECK(cfg.ip == "192.168.1.10");
        CHECK(cfg.port == 7000);
    }

    SUBCASE("CLI flags override config file") {
        Config cfg;
        REQUIRE(runLoadConfig(
            {"prog", "--config", file.path(), "--ip", "127.0.0.2", "--port", "9999"}, cfg));
        CHECK(cfg.ip == "127.0.0.2");
        CHECK(cfg.port == 9999);
    }

    SUBCASE("rejects invalid CLI inputs") {
        Config cfg;
        CHECK_FALSE(runLoadConfig({"prog", "--unknown", "val"}, cfg));
        CHECK_FALSE(runLoadConfig({"prog", "-p"}, cfg));
        CHECK_FALSE(runLoadConfig({"prog", "-p", "8080abc"}, cfg));
        CHECK_FALSE(runLoadConfig({"prog", "-p", "0"}, cfg));
    }
}
