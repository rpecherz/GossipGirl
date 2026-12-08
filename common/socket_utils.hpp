#pragma once
#include <cstddef>
#include <sys/types.h>

constexpr std::size_t BUFFER_SIZE = 1024;

bool sendAll(int fd, const char* data, std::size_t size);

ssize_t receiveData(int fd, char* buffer, std::size_t size);
ssize_t receiveAll(int fd, char* buffer, std::size_t size);
ssize_t receiveExact(int fd, char* buffer, std::size_t size);


void logError(const char* operation);
void logMessage(const char* message);
void logData(const char* data, std::size_t size);