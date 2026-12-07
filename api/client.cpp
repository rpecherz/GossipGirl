#include "client.hpp"

#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>

#include <csignal>
#include <exception>

#include "../common/socket_utils.hpp"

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

bool Client::connect() {
    if (isConnected()) {
        return true;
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

    fd_ = fd;
    return true;
}

bool Client::send(const Message& message) {
    if (!isConnected()) {
        logMessage("Brak polaczenia z demonem");
        return false;
    }

    const std::string data = serialize(message);
    if (!sendAll(fd_, data.data(), data.size())) {
        disconnect();
        return false;
    }

    //na razie koniec nadawania jest sygnalizowany przerwaniem
    //do zmiany w przyszłości
    shutdown(fd_, SHUT_WR);
    return true;
}

bool Client::receive(Message& message) {
    if (!isConnected()) {
        logMessage("Brak polaczenia z demonem");
        return false;
    }

    char buffer[BUFFER_SIZE];
    const ssize_t received = receiveAll(fd_, buffer, sizeof(buffer));
    if (received <= 0) {
        disconnect();
        return false;
    }

    try {
        message = deserialize(buffer, static_cast<std::size_t>(received));
    } catch (const std::exception& e) {
        logMessage(e.what());
        disconnect();
        return false;
    }

    //na razie odebranie odpowiedzi kończy się tym, że zamykamy polaczenie
    //do zmiany w przyszłości
    disconnect();
    return true;
}

void Client::disconnect() {
    if (fd_ >= 0) {
        close(fd_);
        fd_ = -1;
    }
}
