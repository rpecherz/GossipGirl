#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>

#include <exception>
#include <iostream>
#include <string>
#include "socket_utils.hpp"
#include <csignal>

#include "message.hpp"

int main()
{
    signal(SIGPIPE,SIG_IGN);
    const char* address = "127.0.0.1";
    const Message message = {"hello", "bob"};
    const std::string data = serialize(message);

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
    ssize_t received = receiveAll(fd, buffer, sizeof(buffer));
    close(fd);
    if (received < 0) {
        return 1;
    }

    Message reply;
    try {
        reply = deserialize(buffer, received);
    } catch (const std::exception& e) {
        std::cerr << "reply: " << e.what() << std::endl;
        return 1;
    }
    std::cout << reply.recipient << ": " << reply.content << std::endl;

    return 0;
}
