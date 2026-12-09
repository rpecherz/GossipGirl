
#include <arpa/inet.h>
#include <stdint.h>
#include <string>

#include <vector>

#include "socket_utils.hpp"

const uint32_t MAX_FRAME_SIZE = 1024;

bool sendFrame(int fd, const std::string& content) {
    if (content.size() > MAX_FRAME_SIZE) {
        logError("Ramka za duża");
        return false;
    }

    const uint32_t length = htonl(static_cast<uint32_t>(content.size()));

    //wysyłamy najpierw informacje o rozmiarze wiadomości
    if (!sendAll(fd,reinterpret_cast<const char*> (&length),sizeof(length))) return false;

    return sendAll(fd,content.data(),content.size());
}

int receiveFrame(int fd, std::string& received) {
    uint32_t len = 0;

    ssize_t n = receiveExact(fd,reinterpret_cast<char*>(&len),sizeof(len));

    if (n == 0) return 0;
    if (n < 0) return -1;

    const uint32_t length = ntohl(len);
    if (length > MAX_FRAME_SIZE) {
        logMessage("Odebrano zbyt duza ramke");
        return -1;
    }

    std::vector<char> buffer(length);
    if (length > 0) {
        n = receiveExact(fd, buffer.data(), length);
        if (n <= 0) {  
            return -1;
        }
    }

    received.assign(buffer.begin(), buffer.end());
    return 1;
}