#include <iostream>
#include <string>
#include "../api/client.hpp"

int main(int argc, char* argv[]) {
    Config config;
    if (!loadConfig(argc, argv, config)) {
        std::cerr << "[1] loadConfig failed\n";
        return 1;
    }

    Client client(config);

    client.connect();

    if (!client.isConnected()) {
        std::cerr << "[2] not connected to daemon, ip:" <<  config.ip << ", port: " << std::to_string(config.port) << "\n";
    
        return 1;
    }

    for (int i = 1; i <= 3; i++) {
        Message request;
        request.content = "hello " + std::to_string(i);
        request.recipient = "bob";

        if (!client.send(request)) {
            std::cerr << "[3] send failed\n";
            return 1;
        }

        Message reply;
        if (!client.receive(reply)) {
            std::cerr << "[4] receive failed\n";
            return 1;
        }
        std::cout << reply.recipient << ": " << reply.content << std::endl;
    }
    return 0;
}