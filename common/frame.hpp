#pragma once

#include <string>

bool sendFrame(int fd, const std::string& content);
int receiveFrame(int fd, std::string& received);
int receiveFrame(int fd, std::string& received, std::string& buffer, int timeoutMs);