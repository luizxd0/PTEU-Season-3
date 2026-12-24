#pragma once

namespace NativeClans
{
    enum { CommandCode = 0x6FFF0038, RosterCode, EmblemCode, SelectionCode, Capacity = 100, Side = 32 };
    constexpr int CreationFee = 500000;
    constexpr unsigned NpcTimeout = 120000;
    // Values 1 through 7 also form the dbo.ChangeClan contract.
    enum class Action : int
    {
        Refresh, Create, Join, Leave, Kick, Transfer, Disband, Upload,
        Invite, Decline, Lookup, Offer, Notice, Changed, Invalidate, OpenNpc
    };

    struct Command
    {
        unsigned short length = sizeof(Command), flags = 0;
        unsigned header = CommandCode;
        Action action = Action::Refresh;
        int clan = 0, target = 0;
        unsigned token = 0;
        char text[96] = {};
    };

    struct Member
    {
        int character, job, level, online;
        char name[32];
    };

    struct Roster
    {
        unsigned short length = sizeof(Roster), flags = 0;
        unsigned header = RosterCode;
        int clan = 0, icon = 0, count = 0;
        char name[32] = {}, leader[32] = {};
        Member members[Capacity] = {};
    };

    // Upload identifies a clan by primary key. Replies use its public icon ID.
    struct Emblem
    {
        unsigned short length = sizeof(Emblem), flags = 0;
        unsigned header = EmblemCode;
        int id = 0;
        char name[32] = {};
        unsigned pixels[Side * Side] = {}; // top-down D3DFMT_A8R8G8B8
    };

    // Login supplies the badge independently of the legacy six-slot character list.
    struct SelectionEmblem : Emblem
    {
        char character[32] = {};
        SelectionEmblem() { length = sizeof(SelectionEmblem); header = SelectionCode; }
    };

    static_assert(sizeof(SelectionEmblem)==4172, "Selection emblem wire layout");
    static_assert(sizeof(Command)==120 && sizeof(Roster)==4884 && sizeof(Emblem)==4140, "Clan wire layout");
}
