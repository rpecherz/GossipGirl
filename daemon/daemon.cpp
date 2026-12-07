#include <iostream>
#include <csignal>
#include <exception>
#include <string>
#include <exception>
#include <string>
#include <thread>
#include <system_error>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <unistd.h>
#include "../common/socket_utils.hpp"
#include "../common/message.hpp"
#include "../common/config.hpp"

void handleClient(int client) {
    logMessage("Klient polaczony");

    char buffer[BUFFER_SIZE];
    ssize_t received = receiveAll(client, buffer, sizeof(buffer));

    if (received >= 0) {
        try {
            const std::string reply = serialize(deserialize(buffer, received));
            logData(reply.data(), reply.size());
            sendAll(client, reply.data(), reply.size());
        } catch (const std::exception& e) {
            logMessage(e.what());
        }
    }

    close(client);
    logMessage("Klient rozlaczony");
}

int main(int argc, char* argv[]) {
    Config config;
    if (!loadConfig(argc, argv, config)) {
        return 1;
    }

    //zapobiega zakończeniu programu po zerwaniu połączenia
    signal(SIGPIPE, SIG_IGN);

    int server = socket(AF_INET, SOCK_STREAM, 0);

    if (server < 0) {
        logError("socket");
        return 1;
    }

    //umożliwia ponowne użycie portu po restarcie demona
    int opt = 1;
    setsockopt(server, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));

    sockaddr_in address{};
    address.sin_family = AF_INET;
    address.sin_port = htons(config.port);
    if (inet_pton(AF_INET, config.ip.c_str(), &address.sin_addr) != 1) {
        logMessage("Niepoprawny adres IP");
        close(server);
        return 1;
    }

    if (bind(server, (sockaddr*)&address, sizeof(address)) < 0) {
        logError("bind");
        close(server);
        return 1;
    }

    if (listen(server, 5) < 0) {
        logError("listen");
        close(server);
        return 1;
    }

    logMessage(("Demon nasluchuje na " + config.ip + ":" + std::to_string(config.port) + "...").c_str());

    while (true) {
        int client = accept(server, nullptr, nullptr);

        if (client < 0) {
            logError("accept");
            continue;
        }

        //każdy klient jest obsługiwany przez osobny wątek
        try {
            std::thread worker(handleClient, client);
            worker.detach();
        } catch (const std::system_error&) {
            logMessage("Blad tworzenia watku");
            close(client);
        }
    }

    close(server);
    return 0;
}
