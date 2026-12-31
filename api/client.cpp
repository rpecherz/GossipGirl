#include "client.hpp"

#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>

#include <csignal>
#include <exception>

#include "../common/socket_utils.hpp"
#include "../common/frame.hpp"

Client::Client(const std::string& ip, unsigned short port)
    : ip_(ip), port_(port), fd_(-1) {}

Client::Client(const Config& config)
    : ip_(config.ip), port_(config.port), fd_(-1) {}

Client::~Client() {
    disconnect();
}

bool Client::isConnected() const {
    return fd_ >= 0;
}

bool Client::connect(const std::string& address) {
    if (isConnected()) {
        return address_ == address;
    }
    if (address.empty()) {
        logMessage("Adres klienta nie moze być pusty");
        return false;
    }

    signal(SIGPIPE, SIG_IGN);

    int fd = socket(AF_INET, SOCK_STREAM, 0);
    if (fd < 0) {
        logError("socket");
        return false;
    }

    sockaddr_in server = {};
    server.sin_family = AF_INET;
    server.sin_port = htons(port_);

    if (inet_pton(AF_INET, ip_.c_str(), &server.sin_addr) != 1) {
        logMessage("Niepoprawny adres IP");
        close(fd);
        return false;
    }

    if (::connect(fd, reinterpret_cast<sockaddr*>(&server), sizeof(server)) < 0) {
        logError("connect");
        close(fd);
        return false;
    }

    if (!sendFrame(fd,address)) {
        close(fd);
        return false;
    }

    std::string response;

    if (receiveFrame(fd,response) != 1 || response != "OK") {
        logMessage("Nie udalo sie zarejestrować klienta");
        close(fd);
        return false;
    }

    fd_ = fd;
    address_ = address;
    return true;
}

bool Client::send(const Message& message) {
    if (!isConnected()) {
        logMessage("Brak polaczenia z demonem");
        return false;
    }
    Message outgoing = message;
    outgoing.sender = address_;

    const std::string data = serialize(outgoing);

    if (!sendFrame(fd_, data.data())) {
        disconnect();
        return false;
    }

    return true;
}

bool Client::receive(Message& message) {
    return receive(message, -1) == ReceiveResult::Success;
}

ReceiveResult Client::receive(Message& message, int timeoutMs) {
    if (!isConnected()) {
        logMessage("Brak polaczenia z demonem");
        return ReceiveResult::Disconnected;
    }

    std::string received;
    int status = receiveFrame(fd_, received, receiveBuffer_, timeoutMs);

    if (status == -2) { return ReceiveResult::Timeout; }

    if (status == 0) {
        disconnect();
        return ReceiveResult::Disconnected;
    }

    if (status < 0) {
        disconnect();
        return ReceiveResult::Error;
    }

    try {
        message = deserialize(received.data(), received.size());
    } catch (const std::exception& e) {
        logMessage(e.what());
        disconnect();
        return ReceiveResult::Error;
    }

    return ReceiveResult::Success;
}

void Client::disconnect() {
    if (fd_ >= 0) {
        close(fd_);
        fd_ = -1;
    }

    address_.clear();
    receiveBuffer_.clear();

}
