#include "server.hpp"

#include <string>
#include <system_error>
#include <thread>

#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>

#include "client_handler.hpp"
#include "../common/socket_utils.hpp"

int createServerSocket(const Config& config) {
    int server = socket(AF_INET, SOCK_STREAM, 0);
    if (server < 0) {
        logError("socket");
        return -1;
    }

    //umozliwia ponowne uzycie portu po restarcie demona
    int opt = 1;
    setsockopt(server, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));

    sockaddr_in address{};
    address.sin_family = AF_INET;
    address.sin_port = htons(config.port);

    if (inet_pton(AF_INET, config.ip.c_str(), &address.sin_addr) != 1) {
        logMessage("Niepoprawny adres IP");
        close(server);
        return -1;
    }

    if (bind(server, reinterpret_cast<sockaddr*>(&address), sizeof(address)) < 0) {
        logError("bind");
        close(server);
        return -1;
    }

    if (listen(server, 5) < 0) {
        logError("listen");
        close(server);
        return -1;
    }

    logMessage(("Demon nasluchuje na " + config.ip + ":" +
                std::to_string(config.port) + "...").c_str());
    return server;
}

void runServer(int socket) {
    while (true) {
        int client = accept(socket, nullptr, nullptr);

        if (client < 0) {
            logError("accept");
            continue;
        }

        // Kazdy klient jest obslugiwany przez osobny watek
        try {
            std::thread worker(handleClient, client);
            worker.detach();
        } catch (const std::system_error&) {
            logMessage("Blad tworzenia watku");
            close(client);
        }
    }
}
