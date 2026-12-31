#pragma once

#include <string>

#include "../common/config.hpp"
#include "../common/message.hpp"

enum class ReceiveResult{
    Success,
    Timeout,
    Disconnected,
    Error
};

class Client {
public:
    Client(const std::string& ip, unsigned short port);
    explicit Client(const Config& config);
    ~Client();

    Client(const Client&) = delete;
    Client& operator=(const Client&) = delete;

    bool connect(const std::string& address);
    bool send(const Message& message);
    bool receive(Message& message);
    ReceiveResult receive(Message& message, int timeoutMs);
    void disconnect();

    bool isConnected() const;

private:
    std::string ip_;
    unsigned short port_;
    int fd_;
    std::string address_;
    std::string receiveBuffer_;
};
