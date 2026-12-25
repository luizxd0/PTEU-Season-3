#pragma once

namespace PartyFinder
{
    enum { Opcode = 0x6FFF0035, Rows = 6, Members = 6, AnyMap = -1, MaxLevel = 150 };
    enum Action { Browse, List, Remove, Join };
    enum Status { Available, Listed, RequestsOff, NotLeader, Full, Hidden };

    // Every request carries the filters, so the reply always shows the page being viewed.
    struct Request
    {
        unsigned short length = sizeof(Request), flags = 0;
        unsigned header = Opcode;
        int action = Browse, page = 0;
        int map = AnyMap;
        int target = 0;              // Join
        int minLevel = 0, mode = 0;  // List
        char search[24] = {};
        char title[32] = {}, note[120] = {};
    };

    struct Member
    {
        int level, job;
        char name[32];
    };

    // The leader is the first member.
    struct Entry
    {
        int id, map, mode, minLevel, count;
        char title[32], note[120];
        Member members[Members];
    };

    struct Result
    {
        unsigned short length = sizeof(Result), flags = 0;
        unsigned header = Opcode;
        int status = Available, page = 0, total = 0;
        Entry rows[Rows] = {};
    };

    static_assert(sizeof(Request) == 208 && sizeof(Entry) == 412 && sizeof(Result) == 2492,
        "Party Finder packet layout");
}
