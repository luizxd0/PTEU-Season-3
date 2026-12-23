#pragma once
// Same first eight bytes as Packet, including the two transport-owned flags.
struct AutoPlayTimePacket
{
    enum { Opcode = 0x6FFF0034, Query = 0, Hunt = 1, Pause = 2,
           Unlimited = -1, Unavailable = -2, Busy = -3, DailyMs = 3600000, LeaseMs = 10000 };
    unsigned short length = sizeof(AutoPlayTimePacket);
    unsigned short flags = 0;
    unsigned header = Opcode;
    unsigned sequence = 0;
    int mode = Query;
    int remaining = Unavailable;
    int reset = 0;

    bool Valid() const { return length == sizeof(*this) && header == Opcode && mode >= Query && mode <= Pause; }
};
static_assert(sizeof(AutoPlayTimePacket) == 24, "Auto Play wire format");
