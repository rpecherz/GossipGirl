#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>

#include <iostream>
#include <string>
#include "../common/socket_utils.hpp"
#include <csignal>

#include "../common/message.cpp"
#include "../third_party/nlohmann/json.hpp"

int main()
{
    signal(SIGPIPE,SIG_IGN);
    const char* address = "127.0.0.1";
    const Message message = {"hello"};
    const std::string data = nlohmann::json(message).dump();

    int fd = socket(AF_INET, SOCK_STREAM, 0);
    if (fd < 0) {
        logError("socket");
        return 1;
    }

    sockaddr_in server = {};
    server.sin_family = AF_INET;
    server.sin_port = htons(PORT);
    inet_pton(AF_INET, address, &server.sin_addr);

    if (connect(fd, reinterpret_cast<sockaddr*>(&server), sizeof(server)) < 0) {
        logError("connect");
        close(fd);
        return 1;
    }

    if (!sendAll(fd, data.data(), data.size())) {
        close(fd);
        return 1;
    }

    shutdown(fd, SHUT_WR);

    char buffer[BUFFER_SIZE];
    size_t received = 0;
    while (received < sizeof(buffer)) {
        ssize_t n = receiveData(fd, buffer + received, sizeof(buffer) - received);
        if (n < 0) {
            close(fd);
            return 1;
        }
        if (n == 0) {
            break;
        }
        received += n;
    }
    close(fd);

    Message reply;
    try {
        reply = nlohmann::json::parse(buffer, buffer + received).get<Message>();
    } catch (const nlohmann::json::exception& e) {
        std::cerr << "reply: " << e.what() << std::endl;
        return 1;
    }
    std::cout << reply.content << std::endl;

    return 0;
}
