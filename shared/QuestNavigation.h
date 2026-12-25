#pragma once

// Where the goals of a quest are. The game server knows every NPC and spawn point.
// The client picks the nearest one and finds the way there.
namespace QuestNavigation
{
    enum { Opcode = 0x6FFF003D, MaxNpcs = 8, MaxHunts = 48, MaxPoints = 800 };
    enum Role { HandIn, Craft };

    struct Request
    {
        unsigned short length = sizeof(Request), flags = 0;
        unsigned header = Opcode;
        int quest = 0;
        int monster = 0; // Also find this one, for goals that only the client knows
    };

    struct Npc
    {
        int role, map, x, z;
        char name[40];
    };

    // One monster on one map. It can appear at any of its points.
    struct Hunt
    {
        int monster;       // 0 = every monster
        short item, map;   // item: which required item it drops, or -1
        short first, count;
    };

    struct Point { int x, z; };

    // Only the points in use are sent.
    struct Result
    {
        unsigned short length = 0, flags = 0;
        unsigned header = Opcode;
        int quest = 0, monster = 0;
        int npcs = 0, hunts = 0, points = 0;
        Npc npc[MaxNpcs] = {};
        Hunt hunt[MaxHunts] = {};
        Point point[MaxPoints] = {};

        int Size() const { return int(sizeof(Result) - sizeof(point)) + points * int(sizeof(Point)); }

        bool Valid(int received) const
        {
            if (received < int(sizeof(Result) - sizeof(point)) || npcs < 0 || npcs > MaxNpcs || hunts < 0 ||
                hunts > MaxHunts || points < 0 || points > MaxPoints || received != Size()) return false;
            for (int i = 0; i < hunts; ++i)
                if (hunt[i].first < 0 || hunt[i].count < 0 || hunt[i].first + hunt[i].count > points) return false;
            return true;
        }
    };

    static_assert(sizeof(Request) == 16 && sizeof(Npc) == 56 && sizeof(Hunt) == 12 && sizeof(Result) == 7452,
        "Quest navigation packet layout");
}
