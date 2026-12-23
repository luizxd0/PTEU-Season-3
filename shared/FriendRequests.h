#pragma once

namespace FriendRequests
{
    enum { Opcode = 0x6FFF0036, ProfileOpcode = 0x6FFF0037, Rows = 7, PromptSeconds = 15, LifetimeMs = 20000 };
    enum Action : int
    {
        Request, Pending, Offer, Accept, Decline, Added, Busy, Full, Unavailable, Expired,
        Remove, Removed, SyncRemovals, AcknowledgeRemoval, RemovalFailed
    };

    struct Message
    {
        unsigned short length = sizeof(Message), flags = 0;
        unsigned header = Opcode;
        Action action = Request;
        unsigned token = 0;
        int job = 0;
        char name[32] = {};
    };

    struct Profile
    {
        char name[32];
        int job;
    };

    struct Profiles
    {
        unsigned short length = sizeof(Profiles), flags = 0;
        unsigned header = ProfileOpcode;
        Profile rows[Rows] = {};
    };

    static_assert(sizeof(Message) == 52 && sizeof(Profiles) == 260, "Friend packet layout");
}
