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
    std::cout << "Podaj adres: ";
    std::getline(std::cin, address);

    client.connect(address);

    if (!client.isConnected()) {
        std::cerr << "[2] not connected to daemon, ip:" <<  config.ip << ", port: " << std::to_string(config.port) << "\n";
        return 1;
    }

    std::string mode;
    std::cout << "Wysylanie (1), odbieranie (2), ping (3), timeout (4): ";
    std::getline(std::cin, mode);

    if (mode == "4") {
    while (true) {
        Message reply;

        std::cout << "Oczekiwanie na wiadomosc...\n";

        ReceiveResult result = client.receive(reply, 5000);

        if (result == ReceiveResult::Success) {
            std::cout << reply.sender << ": "
                      << reply.content << std::endl;
        } else if (result == ReceiveResult::Timeout) {
            std::cout << "Timeout - brak wiadomosci\n";
        } else if (result == ReceiveResult::Disconnected) {
            std::cout << "Rozlaczono z demonem\n";
            return 0;
        } else {
            std::cerr << "Blad odbierania\n";
            return 1;
        }
    }
}

    if (mode == "2") {
        for (int i = 1; i <= 3; i++) {
            Message reply;
            if (!client.receive(reply)) {
                std::cerr << "[4] receive failed\n";
                return 1;
            }

            std::cout << reply.sender << ": "<< reply.content << std::endl;
        }

        return 0;

    }

    if (mode != "1" && mode != "3") {
        std::cerr << "Niepoprawny tryb\n";
        return 1;
    }

    std::string recipient;
    std::cout << "Podaj adres odbiorcy: ";
    std::getline(std::cin, recipient);

    for (int i = 1; i <= 3; i++) {
        Message request;
        request.content = "hello " + std::to_string(i);
        request.recipient = recipient;

        if (!client.send(request)) {
            std::cerr << "[3] send failed\n";
            return 1;
        }

        std::cout <<"Wysłano: " << request.content << std::endl;

        if (mode == "3") {
            Message reply;

            if (!client.receive(reply)) {
                std::cerr << "[4] receive failed\n";
                return 1;
            }

            std::cout << "Odpowiedz od " << reply.sender << ": " << reply.content << std::endl;
        }
    }
    return 0;
}