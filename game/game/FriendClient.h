#pragma once
#include "../../shared/FriendRequests.h"

namespace FriendClient
{
    void Reset();
    void Sync();
    void ConfirmRemoval(const char* name);
    void RequestFriend(const char* name);
    bool WaitingFor(const char* name);
    void Receive(const FriendRequests::Message& reply);
    void Receive(const FriendRequests::Profiles& reply);
    void Lookup(const char* const* names, int count);
    int Job(const char* name);
}
