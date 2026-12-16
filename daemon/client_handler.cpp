#include "client_handler.hpp"

#include <exception>
#include <memory>
#include <string>
#include <system_error>
#include <thread>

#include <sys/socket.h>
#include <unistd.h>

#include "client_registry.hpp"
#include "client_session.hpp"
#include "../common/frame.hpp"
#include "../common/message.hpp"
#include "../common/socket_utils.hpp"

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
            moveMessageToInbox(message);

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