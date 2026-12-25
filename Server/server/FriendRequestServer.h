#pragma once
#include "../../shared/FriendRequests.h"
#include "../../shared/OnlinePlayers.h"

namespace FriendRequests
{
    void Handle(User* user, const Message& message);
    void Lookup(User* user, const Profiles& request);
    void Tick();
    void Disconnect(User* user);
    bool OnlineListReady(User* user);
}

namespace OnlinePlayers
{
    void Handle(User* user, const Request& request);
}
