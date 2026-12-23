#pragma once
#include "../../shared/FriendRequests.h"

namespace FriendRequests
{
    void Handle(User* user, const Message& message);
    void Lookup(User* user, const Profiles& request);
    void Tick();
    void Disconnect(User* user);
}
