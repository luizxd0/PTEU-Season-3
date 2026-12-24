#pragma once
#include "../../shared/NativeClans.h"

namespace ClanClient
{
    void Receive(Packet* packet);
    void Reset();
    void ClearSelection();
    void ReceiveSelection(const NativeClans::SelectionEmblem& image);
    EXESurfaceOld* SelectionBadge(const char* character, const char** name);
    void Sync(bool visible = false);
    void Invite(const char* name);
    void Ask(NativeClans::Action action, unsigned npcToken = 0);
    void Confirm(NativeClans::Action action, const NativeClans::Member* target = nullptr, unsigned npcToken = 0);
    void ChooseEmblem();
    bool Leader();
    bool Loaded();
    const NativeClans::Roster& Members();
    EXESurfaceOld* Badge(int icon, char** name = nullptr);
}
