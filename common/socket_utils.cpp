#include "socket_utils.hpp"
#include <iostream>
#include <mutex>
#include <cerrno>
#include <cstring>
#include <sys/socket.h>

namespace {
    std::mutex outputMutex;
}

//synchronizacja wypisywania komunikatów
void logMessage(const char* message) {
    std::lock_guard<std::mutex> lock(outputMutex);
    std::cout << message << "\n";
}

void logData(const char* data, std::size_t size) {
    std::lock_guard<std::mutex> lock(outputMutex);
    std::cout.write(data, size);
    std::cout << "\n";
}

//wspólna obsługa błędów systemowych
void logError(const char* operation) {
    int error = errno;

    std::lock_guard<std::mutex> lock(outputMutex);
    std::cerr << operation << ": "
              << std::strerror(error) << "\n";
}

bool sendAll(int fd, const char* data, std::size_t size) {
    std::size_t sent = 0;

    while (sent < size) {
        ssize_t n = send(fd, data + sent, size - sent, 0);

        if (n < 0 && errno == EINTR) {
            continue;
        }

        if (n <= 0) {
            if (n == 0) {
                errno = EPIPE;
            }

            logError("send");
            return false;
        }

        sent += n;
    }

    return true;
}

//odbieranie pojedynczego fragmentu danych
ssize_t receiveData(int fd, char* buffer, std::size_t size) {
    ssize_t n;

    do {
        n = recv(fd, buffer, size, 0);
    } while (n < 0 && errno == EINTR);

    if (n < 0) { logError("recv");}

    return n;
}