#pragma once

namespace PartyFinder
{
    enum { Opcode = 0x6FFF0035, Rows = 7 };
    enum Action { Browse, List, Remove };
    enum Status { Available, Listed, RequestsOff, NotLeader, Full, Hidden };

    struct Request
    {
        unsigned short length = sizeof(Request), flags = 0;
        unsigned header = Opcode;
        int action = Browse, page = 0;
    };

    struct Entry
    {
        int id, level, job, map, members;
        char name[32];
    };

    struct Result
    {
        unsigned short length = sizeof(Result), flags = 0;
        unsigned header = Opcode;
        int status = Available, page = 0, total = 0;
        Entry rows[Rows] = {};
    };

    static_assert(sizeof(Request) == 16 && sizeof(Result) == 384, "Party Finder packet layout");
}
