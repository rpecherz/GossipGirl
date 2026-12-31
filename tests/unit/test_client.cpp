#include <doctest/doctest.h>

#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>

#include <string>
#include <thread>

#include "client.hpp"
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
}

TEST_CASE("Client connect fails cleanly on invalid IP") {
    Client client("not-a-valid-ip", 8080);

    CHECK_FALSE(client.connect());
    CHECK_FALSE(client.isConnected());
}

TEST_CASE("Client connect fails cleanly on refused port") {
    FdGuard unbound_listener(::socket(AF_INET, SOCK_STREAM, 0));
    REQUIRE(unbound_listener.get() >= 0);

    // Bound but not listening -> kernel responds with ECONNREFUSED and reserves the port
    const unsigned short port = bindEphemeralLoopback(unbound_listener.get());

    Client client("127.0.0.1", port);
    CHECK_FALSE(client.connect());
    CHECK_FALSE(client.isConnected());
}

TEST_CASE("Client full send and receive round-trip against loopback server") {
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

        char buffer[BUFFER_SIZE] = {};
        const ssize_t n = receiveAll(conn.get(), buffer, sizeof(buffer));
        if (n <= 0) {
            return;
        }

        const Message req = deserialize(buffer, static_cast<std::size_t>(n));
        Message resp;
        resp.recipient = req.recipient;
        resp.content = "echo:" + req.content;

        const std::string encoded = serialize(resp);
        server_ok = sendAll(conn.get(), encoded.data(), encoded.size());
    });

    Client client("127.0.0.1", port);
    const bool connected = client.connect();
    bool sent = false;
    bool received = false;
    Message reply;

    if (connected) {
        CHECK(client.isConnected());

        Message request;
        request.content = "ping";
        request.recipient = "alice";
        sent = client.send(request);
        if (sent) {
            received = client.receive(reply);
        }
    } else {
        ::shutdown(server.get(), SHUT_RDWR);
    }

    server_thread.join();

    REQUIRE(connected);
    REQUIRE(sent);
    REQUIRE(received);
    REQUIRE(server_ok);
    CHECK(reply.recipient == "alice");
    CHECK(reply.content == "echo:ping");
    CHECK_FALSE(client.isConnected());
}

TEST_CASE("Client receive fails and disconnects on malformed server response") {
    FdGuard server(::socket(AF_INET, SOCK_STREAM, 0));
    REQUIRE(server.get() >= 0);

    const unsigned short port = bindEphemeralLoopback(server.get());
    REQUIRE(::listen(server.get(), 1) == 0);

    std::thread server_thread([&]() {
        FdGuard conn(::accept(server.get(), nullptr, nullptr));
        if (conn.get() < 0) {
            return;
        }

        char buffer[BUFFER_SIZE] = {};
        receiveAll(conn.get(), buffer, sizeof(buffer));

        const std::string garbage = "{broken-json";
        sendAll(conn.get(), garbage.data(), garbage.size());
    });

    Client client("127.0.0.1", port);
    const bool connected = client.connect();
    bool sent = false;
    bool received = true;

    if (connected) {
        Message request;
        request.content = "hi";
        request.recipient = "bob";
        sent = client.send(request);
        if (sent) {
            Message reply;
            received = client.receive(reply);
        }
    } else {
        ::shutdown(server.get(), SHUT_RDWR);
    }

    server_thread.join();

    REQUIRE(connected);
    REQUIRE(sent);
    CHECK_FALSE(received);
    CHECK_FALSE(client.isConnected());
}
