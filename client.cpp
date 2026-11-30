#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>

#include <iostream>
#include <string>
#include "socket_utils.hpp"
#include <csignal>

int main()
{
    signal(SIGPIPE,SIG_IGN);
    const char* address = "127.0.0.1";
    const std::string message = "{\"msg\":\"hello\"}";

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

    if (!sendAll(fd, message.data(), message.size())) {
        close(fd);
        return 1;
    }

    shutdown(fd, SHUT_WR);

    std::string reply;
    char buffer[BUFFER_SIZE];
    while (true) {
        ssize_t n = receiveData(fd, buffer, sizeof(buffer));
        if (n < 0) {
            close(fd);
            return 1;
        }
        if (n == 0) {
            break;
        }
        reply.append(buffer, n);
    }

    std::cout << reply << std::endl;

    close(fd);
    return 0;
}
