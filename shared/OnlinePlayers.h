#pragma once

// Players online on this game server, highest level first.
namespace OnlinePlayers
{
    enum { Opcode = 0x6FFF003C, Rows = 6, Classes = 11, LevelRange = 10 };

    struct Request
    {
        unsigned short length = sizeof(Request), flags = 0;
        unsigned header = Opcode;
        int page = 0, job = 0, nearLevel = 0; // job 0 = every class
    };

    struct Entry
    {
        int id, level, job;
        char name[32];
    };

    struct Result
    {
        unsigned short length = sizeof(Result), flags = 0;
        unsigned header = Opcode;
        int page = 0, job = 0, nearLevel = 0;
        int online = 0, total = 0, rank = 0;  // everyone, matching the filters, the reader's place (0 = hidden)
        int counts[Classes] = {};             // per class; [0] is every class. Respects nearLevel only.
        Entry rows[Rows] = {};
    };

    static_assert(sizeof(Request) == 20 && sizeof(Result) == 340, "Online players packet layout");
}
