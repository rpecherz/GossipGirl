#include <iostream>
#include <map>
#include <mutex>

#include "client_registry.hpp"
#include "client_session.hpp"
#include "../common/socket_utils.hpp"

namespace {
    std::map<std::string, std::shared_ptr<ClientSession>> clients;
    std::mutex clientsMutex;
    std::map<std::string,std::queue<Message>> pendingMessages;
}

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

void moveMessageToInbox(const Message& message) {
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
