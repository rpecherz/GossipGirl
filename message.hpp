#pragma once

#include <string>

#include <nlohmann/json.hpp>

struct Message {
    std::string content;
};

NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE(Message, content)
