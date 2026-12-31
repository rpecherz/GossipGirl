#include <doctest/doctest.h>

#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>

#include <string>
#include <thread>

#include "client.hpp"
#include "fd_guard.hpp"
#include "frame.hpp"

namespace {

unsigned short bindEphemeralLoopback(int fd) {
    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_port = htons(0);
    REQUIRE(::inet_pton(AF_INET, "127.0.0.1", &addr.sin_addr) == 1);
    REQUIRE(::bind(fd, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) == 0);

    sockaddr_in bound{};
    socklen_t len = sizeof(bound);
    REQUIRE(::getsockname(fd, reinterpret_cast<sockaddr*>(&bound), &len) == 0);
    return ntohs(bound.sin_port);
}

} // namespace

TEST_CASE("Client disconnected state rejects send and receive") {
    Client client("127.0.0.1", 8080);

    CHECK_FALSE(client.isConnected());

    Message msg;
    msg.content = "hello";
    msg.recipient = "bob";
    CHECK_FALSE(client.send(msg));

    Message reply;
    CHECK_FALSE(client.receive(reply));
    CHECK(client.receive(reply, 50) == ReceiveResult::Disconnected);
}

TEST_CASE("Client connect validates address, IP, and port") {
    SUBCASE("empty client address") {
        Client client("127.0.0.1", 8080);
        CHECK_FALSE(client.connect(""));
        CHECK_FALSE(client.isConnected());
    }

    SUBCASE("invalid IP via Config constructor") {
        Config cfg;
        cfg.ip = "not-a-valid-ip";
        cfg.port = 8080;
        Client client(cfg);

        CHECK_FALSE(client.connect("alice"));
        CHECK_FALSE(client.isConnected());
    }

    SUBCASE("refused port") {
        FdGuard unbound_listener(::socket(AF_INET, SOCK_STREAM, 0));
        REQUIRE(unbound_listener.get() >= 0);

        const unsigned short port = bindEphemeralLoopback(unbound_listener.get());
        Client client("127.0.0.1", port);

        CHECK_FALSE(client.connect("alice"));
        CHECK_FALSE(client.isConnected());
    }
}

TEST_CASE("Client connect fails when server rejects registration") {
    FdGuard server(::socket(AF_INET, SOCK_STREAM, 0));
    REQUIRE(server.get() >= 0);

    const unsigned short port = bindEphemeralLoopback(server.get());
    REQUIRE(::listen(server.get(), 1) == 0);

    std::string received_address;
    std::thread server_thread([&]() {
        FdGuard conn(::accept(server.get(), nullptr, nullptr));
        if (conn.get() < 0) {
            return;
        }
        if (receiveFrame(conn.get(), received_address) == 1) {
            sendFrame(conn.get(), "ERROR");
        }
    });

    Client client("127.0.0.1", port);
    const bool connected = client.connect("alice");
    server_thread.join();

    CHECK_FALSE(connected);
    CHECK_FALSE(client.isConnected());
    CHECK(received_address == "alice");
}

TEST_CASE("Client persistent multi-message send, receive, and timeout") {
    FdGuard server(::socket(AF_INET, SOCK_STREAM, 0));
    REQUIRE(server.get() >= 0);

    const unsigned short port = bindEphemeralLoopback(server.get());
    REQUIRE(::listen(server.get(), 1) == 0);

    bool server_ok = false;
    std::thread server_thread([&]() {
        FdGuard conn(::accept(server.get(), nullptr, nullptr));
        if (conn.get() < 0) {
            return;
        }

        std::string addr;
        if (receiveFrame(conn.get(), addr) != 1 || addr != "alice") {
            return;
        }
        if (!sendFrame(conn.get(), "OK")) {
            return;
        }

        for (int i = 1; i <= 3; ++i) {
            std::string raw;
            if (receiveFrame(conn.get(), raw) != 1) {
                return;
            }
            const Message req = deserialize(raw.data(), raw.size());
            if (req.sender != "alice") {
                return;
            }

            Message resp;
            resp.sender = req.recipient;
            resp.recipient = req.sender;
            resp.content = "ack:" + req.content;
            if (!sendFrame(conn.get(), serialize(resp))) {
                return;
            }
        }
        server_ok = true;

        // Wait until client disconnects so timeout check sees an open idle socket
        std::string dummy;
        receiveFrame(conn.get(), dummy);
    });

    Client client("127.0.0.1", port);
    const bool connected = client.connect("alice");
    bool all_ok = connected;

    if (connected) {
        CHECK(client.isConnected());
        CHECK(client.connect("alice"));
        CHECK_FALSE(client.connect("other"));

        for (int i = 1; i <= 3 && all_ok; ++i) {
            Message req;
            req.recipient = "bob";
            req.content = "msg-" + std::to_string(i);
            if (!client.send(req)) {
                all_ok = false;
                break;
            }

            Message reply;
            if (client.receive(reply, 1000) != ReceiveResult::Success) {
                all_ok = false;
                break;
            }
            CHECK(reply.sender == "bob");
            CHECK(reply.recipient == "alice");
            CHECK(reply.content == "ack:msg-" + std::to_string(i));
            CHECK(client.isConnected());
        }

        Message idle_reply;
        CHECK(client.receive(idle_reply, 40) == ReceiveResult::Timeout);
        CHECK(client.isConnected());
        client.disconnect();
    } else {
        ::shutdown(server.get(), SHUT_RDWR);
    }

    server_thread.join();

    REQUIRE(connected);
    REQUIRE(all_ok);
    REQUIRE(server_ok);
    CHECK_FALSE(client.isConnected());
}

TEST_CASE("Client receive handles malformed JSON and clean server disconnect") {
    SUBCASE("malformed JSON returns Error and disconnects") {
        FdGuard server(::socket(AF_INET, SOCK_STREAM, 0));
        REQUIRE(server.get() >= 0);

        const unsigned short port = bindEphemeralLoopback(server.get());
        REQUIRE(::listen(server.get(), 1) == 0);

        std::thread server_thread([&]() {
            FdGuard conn(::accept(server.get(), nullptr, nullptr));
            if (conn.get() < 0) {
                return;
            }
            std::string addr;
            if (receiveFrame(conn.get(), addr) == 1 && sendFrame(conn.get(), "OK")) {
                sendFrame(conn.get(), "{broken-json");
            }
        });

        Client client("127.0.0.1", port);
        const bool connected = client.connect("alice");
        ReceiveResult res = ReceiveResult::Success;
        if (connected) {
            Message reply;
            res = client.receive(reply, 1000);
        } else {
            ::shutdown(server.get(), SHUT_RDWR);
        }
        server_thread.join();

        REQUIRE(connected);
        CHECK(res == ReceiveResult::Error);
        CHECK_FALSE(client.isConnected());
    }

    SUBCASE("server EOF returns Disconnected") {
        FdGuard server(::socket(AF_INET, SOCK_STREAM, 0));
        REQUIRE(server.get() >= 0);

        const unsigned short port = bindEphemeralLoopback(server.get());
        REQUIRE(::listen(server.get(), 1) == 0);

        std::thread server_thread([&]() {
            FdGuard conn(::accept(server.get(), nullptr, nullptr));
            if (conn.get() < 0) {
                return;
            }
            std::string addr;
            if (receiveFrame(conn.get(), addr) == 1) {
                sendFrame(conn.get(), "OK");
            }
        });

        Client client("127.0.0.1", port);
        const bool connected = client.connect("alice");
        ReceiveResult res = ReceiveResult::Success;
        if (connected) {
            Message reply;
            res = client.receive(reply, 1000);
        } else {
            ::shutdown(server.get(), SHUT_RDWR);
        }
        server_thread.join();

        REQUIRE(connected);
        CHECK(res == ReceiveResult::Disconnected);
        CHECK_FALSE(client.isConnected());
    }
}
