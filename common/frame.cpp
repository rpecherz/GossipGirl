#include <poll.h>
#include <sys/socket.h>
#include <chrono>
#include <cerrno>
#include <cstring>
#include <climits>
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

int receiveFrame(int fd, std::string& received, std::string& buffer, int timeoutMs){

    using namespace std::chrono;
    auto deadline = steady_clock::now() + milliseconds(timeoutMs);

    while (true){
        if (buffer.size() >= sizeof(uint32_t)){
            uint32_t len;
            std::memcpy(&len, buffer.data(), sizeof(len));
            uint32_t length = ntohl(len);

            if (length > MAX_FRAME_SIZE){
                logMessage("Odebrano zbyt duza ramke");
                return -1;
            }

            if (buffer.size() >= sizeof(len) + length){
                received = buffer.substr(sizeof(len), length);
                buffer.erase(0, sizeof(len) + length);
                return 1;
            }
        }

        int remaining = -1;

        if (timeoutMs >= 0) {
            auto now = steady_clock::now();

            if (now >= deadline){ return -2; }

            auto ms = duration_cast<milliseconds>(deadline - now).count();

            remaining = ms >= INT_MAX? INT_MAX :static_cast<int>(ms) +1;

        }

        pollfd pfd = {};
        pfd.fd = fd;
        pfd.events = POLLIN;
        int status = poll(&pfd, 1, remaining);

        if (status == 0) { continue; }

        if (status < 0){
            if (errno == EINTR) { continue; }
            logError("poll");
            return -1;
        }

        char chunk[1024];
        ssize_t n = recv(fd, chunk, sizeof(chunk), MSG_DONTWAIT);

        if (n == 0) { return buffer.empty() ? 0 : -1; }

        if (n < 0) {

            if (errno == EINTR || errno == EAGAIN || errno == EWOULDBLOCK) { continue; }

            logError("recv");
            return -1;

        }

        buffer.append(chunk, static_cast<std::size_t>(n));
    }
}