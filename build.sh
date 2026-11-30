#!/usr/bin/env bash
set -e

g++ -std=c++11 -Wall -Wextra -pedantic -pthread daemon.cpp socket_utils.cpp -o daemon
g++ -std=c++11 -Wall -Wextra -pedantic -pthread -Ithird_party client.cpp socket_utils.cpp -o client
