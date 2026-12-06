#include <iostream>
#include "../api/client.hpp"

int main() {
    Client client("127.0.0.1", 8080);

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