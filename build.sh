#!/usr/bin/env bash
set -e

g++ -std=c++11 -Wall -Wextra -pedantic -pthread -Ithird_party daemon.cpp message.cpp socket_utils.cpp -o daemon
g++ -std=c++11 -Wall -Wextra -pedantic -pthread -Ithird_party client.cpp message.cpp socket_utils.cpp -o client
