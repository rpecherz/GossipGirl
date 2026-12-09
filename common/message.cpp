#include "message.hpp"

#include "../third_party/nlohmann/json.hpp"

NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE(Message, content, recipient, sender)


std::string serialize(const Message& message) {
    return nlohmann::json(message).dump();
}

Message deserialize(const char* data, std::size_t size) {
    return nlohmann::json::parse(data, data + size).get<Message>();
}
