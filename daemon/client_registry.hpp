#pragma once

#include <memory>
#include <string>

#include "client_session.hpp" 
#include "../common/message.hpp"


//zapisuje klienta do znanych
//jeśli były jakieś zawieszone wiadomości, przerzuci je do jego inboxa
bool registerClient(
    const std::string& address,
    const std::shared_ptr<ClientSession>& session
);


void moveMessageToInbox(const Message& message);

void unregisterClient(
    const std::string& address,
    const std::shared_ptr<ClientSession>& session
);