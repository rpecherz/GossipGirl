#pragma once

#include "../common/config.hpp"

//Tworzy gniazdo nasluchujące. Używa do tego konfiguracji
//Zwraca deskryptor gniazdac(int) lub -1 w przypadku błędu
int createServerSocket(const Config& config);

//Uruchamia serwer. w pętli akceptuje połączenia oraz daje
//każdemy klientowi osobny wątek
void runServer(int server);