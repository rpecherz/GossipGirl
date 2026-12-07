#include <iostream>
#include "../api/client.hpp"

int main(int argc, char* argv[]) {
    Config config;
    if (!loadConfig(argc, argv, config)) {
        return 1;
    }

    Client client(config);

    if (!client.connect()) {
        return 1;
    }

    Message request;
    request.content = "hello";
    request.recipient = "bob";

    if (!client.send(request)) {
        return 1;
    }

    Message reply;
    if (!client.receive(reply)) {
        return 1;
    }

    std::cout << reply.recipient << ": " << reply.content << std::endl;
    return 0;
}
