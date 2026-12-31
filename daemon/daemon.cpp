#include <iostream>
#include <csignal>
#include <exception>
#include <string>
#include <thread>
#include <system_error>
#include <map>
#include <queue>
#include <mutex>
#include <memory>
#include <condition_variable>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <unistd.h>
#include "../common/socket_utils.hpp"
#include "../common/message.hpp"
#include "../common/config.hpp"
#include "../common/frame.hpp"

#include "server.hpp"


int main(int argc, char* argv[]) {
    signal(SIGPIPE, SIG_IGN);

    Config config;
    if (!loadConfig(argc, argv, config)) {
        return 1;
    }

    int socket = createServerSocket(config);
    if (socket < 0) {
        return 1;
    }

    runServer(socket);

    close(socket);
    return 0;
}
