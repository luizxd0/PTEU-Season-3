#pragma once
#include "../../shared/Market.h"

// See shared/Market.h. The game server only passes requests on; the rest happens on the login server.
namespace Market
{
    void Handle(User* user, Packet* packet);                // Game server, from a client
    void HandleNet(SocketData* sender, NetRequest& packet); // Login server, from a game server
    void Tick();                                            // Login server, every second
    bool HoldsProperty(const char* character);              // Items or gold that a deletion would lose
}
