#pragma once

<<<<<<< HEAD
#include <string>

#include <nlohmann/json.hpp>

struct Message {
    std::string content;
};

NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE(Message, content)
=======
#include <cstddef>
#include <string>

struct Message {
    std::string content;
    std::string recipient;
};

std::string serialize(const Message& message);
Message deserialize(const char* data, std::size_t size);
>>>>>>> f3905c1 (Refactored everything, 5 files, changed makefile and fixed includes accordingly)
