#pragma once
#include "../../shared/NativeClans.h"

namespace ClanServer
{
    struct CreatePacket : Packet
    {
        int object, character;
        char name[17];
        char error[96];
    };
    void OpenNpc(User* user, UnitData* npc);
    void HandleCreate(SocketData* sender, CreatePacket& packet);
    void SendSelection(User* user, const PacketUserInfo& list);
    void Load(User* user);
    void Disconnect(User* user);
    void Handle(User* user, NativeClans::Command request);
    void Upload(User* user, NativeClans::Emblem& emblem);
}
