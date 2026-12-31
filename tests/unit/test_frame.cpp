#include <doctest/doctest.h>

#include <arpa/inet.h>
#include <sys/socket.h>

#include <chrono>
#include <cstdint>
#include <cstring>
#include <string>
#include <thread>
#include <vector>

#include "fd_guard.hpp"
#include "frame.hpp"
#include "socket_utils.hpp"

TEST_CASE("frame wire format uses 4-byte network-order length prefix") {
    int fds[2] = {-1, -1};
    REQUIRE(::socketpair(AF_UNIX, SOCK_STREAM, 0, fds) == 0);
    FdGuard writer(fds[0]);
    FdGuard reader(fds[1]);

    const std::string payload = "hello";
    REQUIRE(sendFrame(writer.get(), payload));

    char raw[9] = {};
    REQUIRE(receiveExact(reader.get(), raw, sizeof(raw)) == 9);

    std::uint32_t net_len = 0;
    std::memcpy(&net_len, raw, sizeof(net_len));
    CHECK(ntohl(net_len) == payload.size());
    CHECK(std::string(raw + 4, payload.size()) == payload);
}

TEST_CASE("frame sendFrame and receiveFrame handle empty, max, and oversized payloads") {
    int fds[2] = {-1, -1};
    REQUIRE(::socketpair(AF_UNIX, SOCK_STREAM, 0, fds) == 0);
    FdGuard writer(fds[0]);
    FdGuard reader(fds[1]);

    SUBCASE("empty frame") {
        REQUIRE(sendFrame(writer.get(), ""));
        std::string out = "non-empty";
        REQUIRE(receiveFrame(reader.get(), out) == 1);
        CHECK(out.empty());
    }

    SUBCASE("exact max frame size (1024 bytes)") {
        const std::string max_payload(1024, 'A');
        REQUIRE(sendFrame(writer.get(), max_payload));
        std::string out;
        REQUIRE(receiveFrame(reader.get(), out) == 1);
        CHECK(out == max_payload);
    }

    SUBCASE("rejects outgoing frame larger than 1024 bytes") {
        const std::string too_big(1025, 'B');
        CHECK_FALSE(sendFrame(writer.get(), too_big));
    }
}

TEST_CASE("frame decodes multiple back-to-back frames on one stream") {
    int fds[2] = {-1, -1};
    REQUIRE(::socketpair(AF_UNIX, SOCK_STREAM, 0, fds) == 0);
    FdGuard writer(fds[0]);
    FdGuard reader(fds[1]);

    const std::vector<std::string> frames = {"first", "", "third-message-123"};
    for (const auto& f : frames) {
        REQUIRE(sendFrame(writer.get(), f));
    }

    SUBCASE("blocking receiveFrame") {
        for (const auto& expected : frames) {
            std::string got;
            REQUIRE(receiveFrame(reader.get(), got) == 1);
            CHECK(got == expected);
        }
    }

    SUBCASE("buffered timeout receiveFrame") {
        std::string buffer;
        for (const auto& expected : frames) {
            std::string got;
            REQUIRE(receiveFrame(reader.get(), got, buffer, 500) == 1);
            CHECK(got == expected);
        }
        CHECK(buffer.empty());
    }
}

TEST_CASE("frame reassembles fragmented 1-byte-at-a-time arrival") {
    int fds[2] = {-1, -1};
    REQUIRE(::socketpair(AF_UNIX, SOCK_STREAM, 0, fds) == 0);
    FdGuard writer(fds[0]);
    FdGuard reader(fds[1]);

    const std::string payload = "fragmented-frame";
    const std::uint32_t net_len = htonl(static_cast<std::uint32_t>(payload.size()));
    std::string wire(reinterpret_cast<const char*>(&net_len), sizeof(net_len));
    wire += payload;

    bool send_ok = true;
    std::thread sender([&]() {
        for (char c : wire) {
            if (!sendAll(writer.get(), &c, 1)) {
                send_ok = false;
                break;
            }
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }
    });

    std::string buffer;
    std::string received;
    const int status = receiveFrame(reader.get(), received, buffer, 2000);
    sender.join();

    REQUIRE(send_ok);
    REQUIRE(status == 1);
    CHECK(received == payload);
    CHECK(buffer.empty());
}

TEST_CASE("frame rejects oversized incoming length prefix and truncated frames") {
    SUBCASE("oversized length prefix in blocking receiveFrame") {
        int fds[2] = {-1, -1};
        REQUIRE(::socketpair(AF_UNIX, SOCK_STREAM, 0, fds) == 0);
        FdGuard writer(fds[0]);
        FdGuard reader(fds[1]);

        const std::uint32_t huge_len = htonl(0xFFFFFFFFu);
        REQUIRE(sendAll(writer.get(), reinterpret_cast<const char*>(&huge_len), sizeof(huge_len)));

        std::string out;
        CHECK(receiveFrame(reader.get(), out) == -1);
    }

    SUBCASE("oversized length prefix in buffered receiveFrame") {
        int fds[2] = {-1, -1};
        REQUIRE(::socketpair(AF_UNIX, SOCK_STREAM, 0, fds) == 0);
        FdGuard writer(fds[0]);
        FdGuard reader(fds[1]);

        const std::uint32_t too_big = htonl(1025u);
        REQUIRE(sendAll(writer.get(), reinterpret_cast<const char*>(&too_big), sizeof(too_big)));

        std::string out;
        std::string buffer;
        CHECK(receiveFrame(reader.get(), out, buffer, 500) == -1);
    }

    SUBCASE("truncated payload before EOF returns -1") {
        int fds[2] = {-1, -1};
        REQUIRE(::socketpair(AF_UNIX, SOCK_STREAM, 0, fds) == 0);
        FdGuard writer(fds[0]);
        FdGuard reader(fds[1]);

        const std::uint32_t len = htonl(20u);
        REQUIRE(sendAll(writer.get(), reinterpret_cast<const char*>(&len), sizeof(len)));
        REQUIRE(sendAll(writer.get(), "short", 5));
        writer.close();

        std::string out;
        CHECK(receiveFrame(reader.get(), out) == -1);
    }

    SUBCASE("clean EOF returns 0") {
        int fds[2] = {-1, -1};
        REQUIRE(::socketpair(AF_UNIX, SOCK_STREAM, 0, fds) == 0);
        FdGuard writer(fds[0]);
        FdGuard reader(fds[1]);

        writer.close();

        std::string out;
        std::string buffer;
        CHECK(receiveFrame(reader.get(), out, buffer, 500) == 0);
    }
}

TEST_CASE("frame buffered receiveFrame times out and preserves partial bytes") {
    int fds[2] = {-1, -1};
    REQUIRE(::socketpair(AF_UNIX, SOCK_STREAM, 0, fds) == 0);
    FdGuard writer(fds[0]);
    FdGuard reader(fds[1]);

    std::string out;
    std::string buffer;

    CHECK(receiveFrame(reader.get(), out, buffer, 40) == -2);

    const std::string payload = "split-across-timeout";
    const std::uint32_t net_len = htonl(static_cast<std::uint32_t>(payload.size()));
    REQUIRE(sendAll(writer.get(), reinterpret_cast<const char*>(&net_len), sizeof(net_len)));
    REQUIRE(sendAll(writer.get(), payload.data(), 5));

    CHECK(receiveFrame(reader.get(), out, buffer, 40) == -2);
    CHECK_FALSE(buffer.empty());

    REQUIRE(sendAll(writer.get(), payload.data() + 5, payload.size() - 5));
    REQUIRE(receiveFrame(reader.get(), out, buffer, 500) == 1);
    CHECK(out == payload);
    CHECK(buffer.empty());
}
