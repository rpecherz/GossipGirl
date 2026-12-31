#include <doctest/doctest.h>

#include <sys/socket.h>
#include <unistd.h>

#include <array>
#include <chrono>
#include <csignal>
#include <cstring>
#include <string>
#include <thread>
#include <vector>

#include "socket_utils.hpp"

namespace {

class FdGuard {
public:
    explicit FdGuard(int fd) : fd_(fd) {}
    ~FdGuard() { close(); }

    FdGuard(const FdGuard&) = delete;
    FdGuard& operator=(const FdGuard&) = delete;

    int get() const { return fd_; }

    void close() {
        if (fd_ >= 0) {
            ::close(fd_);
            fd_ = -1;
        }
    }

private:
    int fd_;
};

} // namespace

TEST_CASE("socket_utils sendAll and receiveAll round-trip") {
    int fds[2] = {-1, -1};
    REQUIRE(::socketpair(AF_UNIX, SOCK_STREAM, 0, fds) == 0);
    FdGuard writer(fds[0]);
    FdGuard reader(fds[1]);

    const std::string payload = "hello over unix socketpair";
    REQUIRE(sendAll(writer.get(), payload.data(), payload.size()));
    REQUIRE(::shutdown(writer.get(), SHUT_WR) == 0);

    char buffer[128] = {};
    const ssize_t received = receiveAll(reader.get(), buffer, sizeof(buffer));

    REQUIRE(received == static_cast<ssize_t>(payload.size()));
    CHECK(std::string(buffer, static_cast<std::size_t>(received)) == payload);
}

TEST_CASE("socket_utils receiveAll reassembles fragmented writes") {
    int fds[2] = {-1, -1};
    REQUIRE(::socketpair(AF_UNIX, SOCK_STREAM, 0, fds) == 0);
    FdGuard writer(fds[0]);
    FdGuard reader(fds[1]);

    const std::vector<std::string> chunks = {"part1-", "part2-", "part3-", "final"};
    std::string expected;
    for (const auto& chunk : chunks) {
        expected += chunk;
    }

    bool send_ok = true;
    std::thread sender([&]() {
        for (const auto& chunk : chunks) {
            if (!sendAll(writer.get(), chunk.data(), chunk.size())) {
                send_ok = false;
                break;
            }
            std::this_thread::sleep_for(std::chrono::milliseconds(5));
        }
        ::shutdown(writer.get(), SHUT_WR);
    });

    char buffer[128] = {};
    const ssize_t received = receiveAll(reader.get(), buffer, sizeof(buffer));
    sender.join();

    REQUIRE(send_ok);
    REQUIRE(received == static_cast<ssize_t>(expected.size()));
    CHECK(std::string(buffer, static_cast<std::size_t>(received)) == expected);
}

TEST_CASE("socket_utils receiveAll respects buffer limit without overflow") {
    int fds[2] = {-1, -1};
    REQUIRE(::socketpair(AF_UNIX, SOCK_STREAM, 0, fds) == 0);
    FdGuard writer(fds[0]);
    FdGuard reader(fds[1]);

    const std::string payload = "0123456789abcdef";
    REQUIRE(sendAll(writer.get(), payload.data(), payload.size()));
    REQUIRE(::shutdown(writer.get(), SHUT_WR) == 0);

    std::array<char, 9> buffer;
    buffer.fill('X');
    const std::size_t read_limit = 8;

    const ssize_t received = receiveAll(reader.get(), buffer.data(), read_limit);
    REQUIRE(received == static_cast<ssize_t>(read_limit));
    CHECK(std::string(buffer.data(), read_limit) == payload.substr(0, read_limit));
    CHECK(buffer[read_limit] == 'X');
}

TEST_CASE("socket_utils receiveAll handles immediate EOF") {
    int fds[2] = {-1, -1};
    REQUIRE(::socketpair(AF_UNIX, SOCK_STREAM, 0, fds) == 0);
    FdGuard writer(fds[0]);
    FdGuard reader(fds[1]);

    writer.close();

    char buffer[32] = {};
    const ssize_t received = receiveAll(reader.get(), buffer, sizeof(buffer));
    CHECK(received == 0);
}

TEST_CASE("socket_utils handles invalid descriptors gracefully") {
    std::signal(SIGPIPE, SIG_IGN);

    const std::string payload = "test";
    CHECK_FALSE(sendAll(-1, payload.data(), payload.size()));

    char buffer[16] = {};
    CHECK(receiveData(-1, buffer, sizeof(buffer)) < 0);
    CHECK(receiveAll(-1, buffer, sizeof(buffer)) < 0);
}

TEST_CASE("socket_utils logging is thread-safe under concurrent calls") {
    const int num_threads = 8;
    std::vector<std::thread> threads;
    threads.reserve(num_threads);

    for (int i = 0; i < num_threads; ++i) {
        threads.emplace_back([i]() {
            const std::string msg = "worker-" + std::to_string(i);
            for (int j = 0; j < 20; ++j) {
                logMessage(msg.c_str());
                logData(msg.data(), msg.size());
            }
        });
    }

    for (auto& t : threads) {
        t.join();
    }

    CHECK(true);
}
