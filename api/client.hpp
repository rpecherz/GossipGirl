#pragma once

#include <string>

#include "../common/config.hpp"
#include "../common/message.hpp"

class Client {
public:
    Client(const std::string& ip, unsigned short port);
    explicit Client(const Config& config);
    ~Client();

    Client(const Client&) = delete;
    Client& operator=(const Client&) = delete;

    bool connect();
    bool send(const Message& message);
    bool receive(Message& message);
    void disconnect();

    bool isConnected() const;

private:
    std::string ip_;
    unsigned short port_;
    int fd_;
};
