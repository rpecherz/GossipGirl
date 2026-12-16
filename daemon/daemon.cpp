#include <iostream>
#include <csignal>
#include <exception>
#include <string>
#include <thread>
#include <system_error>
#include <map>
#include <queue>
#include <mutex>
#include <memory>
#include <condition_variable>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <unistd.h>
#include "../common/socket_utils.hpp"
#include "../common/message.hpp"
#include "../common/config.hpp"
#include "../common/frame.hpp"

struct ClientSession {
    std::queue<Message> inbox;
    std::mutex mutex;
    std::condition_variable condition;
    bool active = true;
};

std::map<std::string, std::shared_ptr<ClientSession>> clients;
std::mutex clientsMutex;
std::map<std::string,std::queue<Message>> pendingMessages;

bool registerClient(
    const std::string& address,
    const std::shared_ptr<ClientSession>& session
) {
    std::lock_guard<std::mutex> lock(clientsMutex);

    if (address.empty() || clients.count(address) > 0) {
        return false;
    }

    auto it = pendingMessages.find(address);
    if (it != pendingMessages.end()) {
        std::lock_guard<std::mutex> sessionLock(session->mutex);
        session->inbox = std::move(it->second);
        pendingMessages.erase(it);
    }

    clients[address] = session;
    return true;
}

void deliverMessage(const Message& message) {
    std::lock_guard<std::mutex> lock(clientsMutex);
    auto it = clients.find(message.recipient);

    if (it == clients.end()) {

        pendingMessages[message.recipient].push(message);
        return;
    }

    auto session = it->second;

    {
        std::lock_guard<std::mutex> sessionLock(session->mutex);
        if (!session->active) { return; }
        session->inbox.push(message);
    }

    session->condition.notify_one();
}
// Wysylanie wiadomosci oczekujacych w kolejce klienta
void sendMessages(
    int client,
    std::shared_ptr<ClientSession> session
) {
    while (true) {
        Message message;

        {
            std::unique_lock<std::mutex> lock(session->mutex);

            session->condition.wait(lock, [&]() {
                return !session->inbox.empty() || !session->active;
            });

            if (!session->active) { break; }

            message = session->inbox.front();
            session->inbox.pop();
        }

        try {
            const std::string data = serialize(message);
            if (data.size() > 1024) {
                logMessage("Wiadomosc za duza - odrzucono");
                continue;
            }

            if (!sendFrame(client, data)) {
                shutdown(client, SHUT_RDWR);
                break;
            }} catch (const std::exception& e) {
                logMessage(e.what());
            }
    }
}

void unregisterClient(
    const std::string& address,
    const std::shared_ptr<ClientSession>& session
) {
    {
        std::lock_guard<std::mutex> lock(clientsMutex);
        clients.erase(address);
        std::lock_guard<std::mutex> sessionLock(session->mutex);
        session->active = false;

        while (!session->inbox.empty()) { session->inbox.pop();}
    }

    session->condition.notify_one();
}

void handleClient(int client) {
    logMessage("Klient polaczony");

    std::string address;

    if (receiveFrame(client, address) != 1){
        close(client);
        return;
    }

    auto session = std::make_shared<ClientSession>();

    if (!registerClient(address,session)){
        sendFrame(client,"ERROR");
        close(client);
        return;
    }

    if (!sendFrame(client, "OK")) {
        unregisterClient(address,session);
        close(client);
        return;
    }

    logMessage(("Zarejestrowano klienta: " + address).c_str());
    std::thread sender;

    try {
        sender = std::thread(sendMessages, client, session);
    } catch (const std::system_error&) {
        logMessage("Blad tworzenia watku wysylajacego");
        unregisterClient(address, session);
        close(client);
        return;
    }

    std::string received;

    while (receiveFrame(client,received) == 1) {
        try {
            Message message = deserialize( received.data(), received.size());
            message.sender = address;
            deliverMessage(message);

        } catch (const std::exception& e) {
            logMessage(e.what());
        }
    }
    unregisterClient(address,session);
    shutdown(client,SHUT_RDWR);
    sender.join();
    close(client);
    logMessage(("Rozłączono klienta: " +address).c_str());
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
