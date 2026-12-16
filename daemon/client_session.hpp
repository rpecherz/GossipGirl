#pragma once

#include <condition_variable>
#include <mutex>
#include <queue>

#include "../common/message.hpp"

struct ClientSession {
    std::queue<Message> inbox;
    std::mutex mutex;
    std::condition_variable condition;
    bool active = true;
};