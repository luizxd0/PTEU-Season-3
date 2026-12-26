#pragma once

#include <string>
#include <winsock2.h>
#include <ws2tcpip.h>

namespace ServerAddress
{
    // Where players connect. "Server" under [Login] in game.ini replaces it, for example
    // with 127.0.0.1 on the server PC, where many routers cannot reach their own public address.
    constexpr char Host[] = "pristontale.servegame.com";
    constexpr char Unresolved[] = "0.0.0.0";

    // Host name or dotted address to dotted IPv4, or an empty string when the lookup fails.
    inline std::string Resolve(const std::string& host)
    {
        std::string ip;
        WSADATA data;
        if (WSAStartup(MAKEWORD(2, 2), &data) != 0)
            return ip;

        addrinfo hints = {}, *found = nullptr;
        hints.ai_family = AF_INET;
        hints.ai_socktype = SOCK_STREAM;
        if (getaddrinfo(host.c_str(), nullptr, &hints, &found) == 0 && found)
        {
            char text[INET_ADDRSTRLEN] = {};
            if (inet_ntop(AF_INET, &reinterpret_cast<sockaddr_in*>(found->ai_addr)->sin_addr, text, sizeof(text)))
                ip = text;
            freeaddrinfo(found);
        }
        WSACleanup();
        return ip;
    }
}
