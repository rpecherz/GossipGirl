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

    std::string address;
    std::cout << "Podaj adres ping-serwera: ";
    std::getline(std::cin, address);

    if (!client.connect(address)) {
        std::cerr << "[2] not connected to daemon\n";
        return 1;
    }

    std::cout << "Ping-serwer oczekuje na wiadomosci\n";

    while (true) {
        Message request;

        // Odbieramy wiadomosc
        if (!client.receive(request)) {
            std::cerr << "[3] receive failed\n";
            return 1;
        }

        std::cout << "Odebrano od " << request.sender
                  << ": " << request.content << std::endl;

        // Przygotowujemy odpowiedz dla nadawcy
        Message reply;
        reply.content = request.content;
        reply.recipient = request.sender;

        // Odsylamy wiadomosc
        if (!client.send(reply)) {
            std::cerr << "[4] send failed\n";
            return 1;
        }

        std::cout << "Odeslano do " << reply.recipient
                  << ": " << reply.content << std::endl;
    }
}