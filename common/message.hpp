#pragma once

#include <cstddef>
#include <string>

struct Message {
    std::string content;
    std::string recipient;
    std::string sender;
};

std::string serialize(const Message& message);
Message deserialize(const char* data, std::size_t size);
