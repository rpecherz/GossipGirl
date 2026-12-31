#include <doctest/doctest.h>

#include <sys/socket.h>

#include <string>

#include "fd_guard.hpp"
#include "socket_utils.hpp"

TEST_CASE("socket_utils receiveExact reads exact byte count and detects EOF") {
    SUBCASE("reads exact count without consuming trailing bytes") {
        int fds[2] = {-1, -1};
        REQUIRE(::socketpair(AF_UNIX, SOCK_STREAM, 0, fds) == 0);
        FdGuard writer(fds[0]);
        FdGuard reader(fds[1]);

        const std::string payload = "1234567890";
        REQUIRE(sendAll(writer.get(), payload.data(), payload.size()));

        char first[4] = {};
        char second[6] = {};
        REQUIRE(receiveExact(reader.get(), first, sizeof(first)) == 4);
        REQUIRE(receiveExact(reader.get(), second, sizeof(second)) == 6);
        CHECK(std::string(first, sizeof(first)) == "1234");
        CHECK(std::string(second, sizeof(second)) == "567890");
    }

    SUBCASE("returns 0 on clean immediate EOF") {
        int fds[2] = {-1, -1};
        REQUIRE(::socketpair(AF_UNIX, SOCK_STREAM, 0, fds) == 0);
        FdGuard writer(fds[0]);
        FdGuard reader(fds[1]);

        writer.close();
        char buffer[8] = {};
        CHECK(receiveExact(reader.get(), buffer, sizeof(buffer)) == 0);
    }

    SUBCASE("returns -1 on premature EOF mid-read") {
        int fds[2] = {-1, -1};
        REQUIRE(::socketpair(AF_UNIX, SOCK_STREAM, 0, fds) == 0);
        FdGuard writer(fds[0]);
        FdGuard reader(fds[1]);

        REQUIRE(sendAll(writer.get(), "abc", 3));
        writer.close();

        char buffer[8] = {};
        CHECK(receiveExact(reader.get(), buffer, sizeof(buffer)) == -1);
    }
}

TEST_CASE("socket_utils handles invalid descriptors gracefully") {
    const std::string payload = "test";
    CHECK_FALSE(sendAll(-1, payload.data(), payload.size()));

    char buffer[16] = {};
    CHECK(receiveData(-1, buffer, sizeof(buffer)) < 0);
    CHECK(receiveExact(-1, buffer, sizeof(buffer)) < 0);
}
