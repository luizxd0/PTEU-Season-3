#include "stdafx.h"
#include "ClanServer.h"
#include <map>

namespace ClanServer
{
using namespace NativeClans;
namespace
{
    struct Session
    {
        DWORD refresh = 0, edit = 0, invite = 0, emblem = 0, lookup = 0;
        int character = 0, object = 0, clan = 0, icon = 0;
        bool leader = false;
        unsigned npcToken = 0;
        DWORD npcOpened = 0;
        int npcId = 0;
        char name[32] = {};
    };
    struct Offer
    {
        User* from;
        int sender, recipient, clan;
        unsigned token;
        DWORD started;
    };
    std::map<User*, Session> sessions;
    std::map<User*, Offer> offers;
    unsigned sequence = 0;

    bool Current(User* user)
    {
        auto it = sessions.find(user);
        return it != sessions.end() && user->IsValidAndInGame() &&
            it->second.character == user->iCharacterID && it->second.object == user->GetID();
    }

    bool Ready(DWORD& last, DWORD interval)
    {
        DWORD now = TICKCOUNT;
        if (last && now - last < interval) return false;
        last = now;
        return true;
    }

    void Notice(User* user, const char* text)
    {
        Command reply;
        reply.action = Action::Notice;
        STRINGCOPY(reply.text, text);
        SENDPACKET(user, &reply, TRUE);
    }

    User* Online(const char* name)
    {
        auto data = UserServer::GetUserdata(name);
        auto user = data ? USERDATATOUSER(data) : nullptr;
        return user && user->IsValidAndInGame() && user->iCharacterID > 0 ? user : nullptr;
    }

    void Broadcast(Command& update)
    {
        for (UINT i = 0; i < USERSERVER->uUsersInGame; ++i)
        {
            User* peer = USERSERVER->pcaUserInGame[i];
            if (peer && !peer->bNetServer && peer->IsValidAndInGame())
                SENDPACKET(peer, &update, TRUE);
        }
    }

    void Apply(User* user, int icon)
    {
        auto data = user->pcUserData;
        data->sCharacterData.iClanID = icon;
        data->iClanID = CHARACTERSERVER->GetClanCode(icon);
        NETSERVER->SendClan(data);
    }

    bool Refresh(User* user)
    {
        auto db = SQLCONNECTION(DATABASEID_ClanDB_4);
        if (!db || !db->Open()) return false;
        Roster roster;
        // A left join gives a clanless character an explicit empty roster.
        bool ok = db->Prepare(
            "SELECT TOP (100) me.ClanID,c.IconID,c.ClanName,c.ClanLeader,m.ID,m.Name,m.JobCode,m.Level "
            "FROM UserDB.dbo.CharacterInfo me LEFT JOIN dbo.ClanList c ON c.ID=me.ClanID "
            "LEFT JOIN UserDB.dbo.CharacterInfo m ON m.ClanID=c.ID WHERE me.ID=? AND me.AccountName=? AND me.Name=? "
            "ORDER BY CASE WHEN m.Name=c.ClanLeader THEN 0 ELSE 1 END,m.Name")
            && db->BindParameterInput(1, PARAMTYPE_Integer, &user->iCharacterID)
            && db->BindParameterInput(2, PARAMTYPE_String, user->pcUserData->szAccountName)
            && db->BindParameterInput(3, PARAMTYPE_String, user->pcUserData->sCharacterData.szName)
            && db->Execute() && db->Fetch()
            && db->GetData(1, PARAMTYPE_Integer, &roster.clan);
        if (ok && roster.clan)
        {
            ok = db->GetData(2, PARAMTYPE_Integer, &roster.icon) && roster.icon > 0
                && db->GetData(3, PARAMTYPE_String, roster.name, sizeof(roster.name))
                && db->GetData(4, PARAMTYPE_String, roster.leader, sizeof(roster.leader));
            while (ok && roster.count < Capacity)
            {
                Member& row = roster.members[roster.count++];
                ok = db->GetData(5, PARAMTYPE_Integer, &row.character)
                    && db->GetData(6, PARAMTYPE_String, row.name, sizeof(row.name))
                    && db->GetData(7, PARAMTYPE_Integer, &row.job)
                    && db->GetData(8, PARAMTYPE_Integer, &row.level);
                if (!db->Fetch()) break;
            }
        }
        db->Close();
        if (!ok) return false;
        for (int i = 0; i < roster.count; ++i)
        {
            Member& row = roster.members[i];
            auto peer = Online(row.name);
            row.online = peer && !peer->pcUserData->bHideMode;
        }
        auto& state = sessions[user];
        const bool changed = state.icon != roster.icon;
        if (changed) state.npcToken = 0;
        state.character = user->iCharacterID;
        state.object = user->GetID();
        state.clan = roster.clan;
        state.icon = roster.icon;
        state.leader = roster.clan && !_stricmp(roster.leader, user->pcUserData->sCharacterData.szName);
        STRINGCOPY(state.name, roster.name);
        Apply(user, state.icon);
        SENDPACKET(user, &roster, TRUE);
        if (changed)
        {
            Command event;
            event.action = Action::Changed;
            event.target = user->GetID();
            event.clan = state.icon;
            Broadcast(event);
            BLESSCASTLESERVER->SendTopClansSync(user);
        }
        return true;
    }

    void Lookup(User* user, int icon)
    {
        auto db = SQLCONNECTION(DATABASEID_ClanDB_4);
        if (!db || !db->Open()) return;
        Emblem reply;
        reply.id = icon;
        bool ok = db->Prepare("SELECT ClanName,Emblem FROM dbo.ClanList WHERE IconID=?")
            && db->BindParameterInput(1, PARAMTYPE_Integer, &icon) && db->Execute() && db->Fetch()
            && db->GetData(1, PARAMTYPE_String, reply.name, sizeof(reply.name))
            && db->GetBinaryData(2, reply.pixels, sizeof(reply.pixels));
        db->Close();
        if (ok) SENDPACKET(user, &reply, TRUE);
    }

    bool Nearby(User* user, UnitData* npc)
    {
        return npc && npc->bActive && npc->sUnitInfo.iClanController && npc->pcMap && npc->pcMap->pcBaseMap &&
            npc->pcMap->pcBaseMap->iMapID == user->GetMapID() &&
            user->pcUserData->sPosition.WithinXZDistance(&npc->sPosition, DISTANCE_XY_10_meters);
    }

    bool AtNpc(User* user, const Session& state, unsigned token)
    {
        return token && state.npcToken == token && TICKCOUNT - state.npcOpened < NpcTimeout &&
            Nearby(user, UNITSERVER->GetUnit(state.npcId));
    }

    void SaveChange(User* user, Command& request, Emblem* image, char (&error)[96])
    {
        auto db = SQLCONNECTION(DATABASEID_ClanDB_4);
        if (!db || !db->Open())
        {
            STRINGCOPY(error, "Clan database unavailable.");
            return;
        }
        int action = static_cast<int>(request.action);
        bool ok = db->Prepare(image ? "EXEC dbo.ChangeClan ?,?,?,?,?,?" : "EXEC dbo.ChangeClan ?,?,?,?,?")
            && db->BindParameterInput(1, PARAMTYPE_Integer, &user->iCharacterID)
            && db->BindParameterInput(2, PARAMTYPE_Integer, &action)
            && db->BindParameterInput(3, PARAMTYPE_Integer, &request.clan)
            && db->BindParameterInput(4, PARAMTYPE_Integer, &request.target)
            && db->BindParameterInput(5, PARAMTYPE_String, request.text)
            && (!image || db->BindParameterInput(6, PARAMTYPE_Binary, image->pixels, sizeof(image->pixels)))
            && db->Execute() && db->Fetch()
            && db->GetData(1, PARAMTYPE_String, error, sizeof(error));
        db->Close();
        if (!ok) STRINGCOPY(error, "Could not save clan changes. Check the server log.");
    }

    void Change(User* user, Command& request, Emblem* image = nullptr)
    {
        char error[96] = {};
        SaveChange(user, request, image, error);
        if (error[0]) return Notice(user, error);
        if (image)
        {
            Command event;
            event.action = Action::Invalidate;
            event.clan = sessions[user].icon;
            Broadcast(event);
            return Notice(user, "Clan emblem updated.");
        }
        if (!Refresh(user)) Notice(user, "Saved. Reopen Clan to refresh your membership.");
        if (request.target > 0)
        {
            for (auto& entry : sessions)
            {
                User* peer = entry.first;
                if (peer->iCharacterID == request.target && Current(peer))
                {
                    Refresh(peer);
                    break;
                }
            }
        }
    }
}

void OpenNpc(User* user, UnitData* npc)
{
    if (!Current(user) && !Refresh(user)) return Notice(user, "Could not load clan membership.");
    if (!Nearby(user, npc)) return Notice(user, "Move closer to the Clan Master.");
    auto& state = sessions[user];
    if (!++sequence) ++sequence;
    state.npcToken = sequence;
    state.npcOpened = TICKCOUNT;
    state.npcId = npc->iID;
    Command open;
    open.action = Action::OpenNpc;
    open.token = state.npcToken;
    open.target = npc->iID;
    SENDPACKET(user, &open, TRUE);
}

// The login server owns inventory gold. Reserve the fee there and restore it
// if the database rejects the name, membership or any other part of creation.
void HandleCreate(SocketData* sender, CreatePacket& packet)
{
    auto data = USERDATABYID(packet.object);
    auto user = data ? USERDATATOUSER(data) : nullptr;
    if (!user || !user->IsValidAndInGame() || user->iCharacterID != packet.character) return;
    if (GAME_SERVER)
    {
        if (!Current(user) || packet.error[95]) return;
        if (packet.error[0]) return Notice(user, packet.error);
        sessions[user].npcToken = 0;
        if (!Refresh(user)) return Notice(user, "Clan created. Reopen Clan to refresh membership.");
        return Notice(user, "Clan created for 500,000 gold.");
    }

    if (packet.name[16] || !packet.name[0]) return;
    if (data->iWarehouseStatus || user->TradeWindowOpen)
        STRINGCOPY(packet.error, "Close the warehouse and trade windows first.");
    else if (data->GetGold() < CreationFee)
        STRINGCOPY(packet.error, "You need 500,000 gold to create a clan.");
    else
    {
        const int before = data->GetGold();
        USERSERVER->SubServerUserGold(data, CreationFee, WHEREID_ClanMoney);
        if (data->GetGold() != before - CreationFee)
            STRINGCOPY(packet.error, "Could not deduct the clan creation fee.");
        else
        {
            Command create;
            create.action = Action::Create;
            STRINGCOPY(create.text, packet.name);
            SaveChange(user, create, nullptr, packet.error);
        }
        if (packet.error[0] && data->GetGold() < before)
            USERSERVER->AddServerUserGold(data, before - data->GetGold(), WHEREID_ClanMoney);

        data->iSaveGold = data->sCharacterData.iGold = data->GetGold();
        PacketSetCharacterGold balance{};
        balance.iLength = sizeof(balance);
        balance.iHeader = PKTHDR_SetGold;
        balance.dwGold = data->GetGold();
        SENDPACKET(user, &balance, TRUE);
    }
    NETSERVER->SendPacket(sender, &packet);
}

void SendSelection(User* user, const PacketUserInfo& list)
{
    if (!user || list.CharCount <= 0 || list.CharCount > 6) return;
    auto db = SQLCONNECTION(DATABASEID_ClanDB_4);
    if (!db || !db->Open()) return;
    if (db->Prepare("SELECT m.Name,c.IconID,c.ClanName,c.Emblem FROM UserDB.dbo.CharacterInfo m "
                    "JOIN dbo.ClanList c ON c.ID=m.ClanID WHERE m.AccountName=?")
        && db->BindParameterInput(1, PARAMTYPE_String, user->pcUserData->szAccountName) && db->Execute())
    {
        while (db->Fetch())
        {
            SelectionEmblem reply;
            if (!db->GetData(1, PARAMTYPE_String, reply.character, sizeof(reply.character))) continue;
            // Seasonal filtering and missing character files can exclude an account's other characters.
            for (int i = 0; i < list.CharCount; ++i)
            {
                if (_stricmp(list.sCharacterData[i].szName, reply.character)) continue;
                if (db->GetData(2, PARAMTYPE_Integer, &reply.id) && reply.id > 0
                    && db->GetData(3, PARAMTYPE_String, reply.name, sizeof(reply.name))
                    && db->GetBinaryData(4, reply.pixels, sizeof(reply.pixels)))
                    SENDPACKET(user, &reply, TRUE);
                break;
            }
        }
    }
    db->Close();
}

void Load(User* user)
{
    // Ignore any clan code embedded in the old character file.
    Disconnect(user);
    if (user->iCharacterID <= 0 || !Refresh(user)) Apply(user, 0);
}

void Disconnect(User* user)
{
    sessions.erase(user);
    offers.erase(user);
    for (auto it = offers.begin(); it != offers.end(); )
        if (it->second.from == user) it = offers.erase(it);
        else ++it;
}

void Handle(User* user, Command request)
{
    auto& state = sessions[user];
    if (request.action == Action::Refresh)
    {
        if (Ready(state.refresh, 750) && !Refresh(user)) Notice(user, "Could not load clan membership.");
        return;
    }
    if (!Current(user)) return;
    if (request.action == Action::Lookup)
    {
        if (request.clan > 0 && Ready(state.lookup, 100)) Lookup(user, request.clan);
        return;
    }
    if (request.action == Action::Invite)
    {
        if (!Ready(state.invite, 3000)) return Notice(user, "Wait before inviting another player.");
        if (!state.leader || state.clan != request.clan || !request.text[0] || request.text[31]) return;
        User* peer = Online(request.text);
        if (!peer || !Current(peer) || peer == user || peer->pcUserData->bHideMode || sessions[peer].clan)
            return Notice(user, "Player unavailable or already in a clan.");
        auto it = offers.find(peer);
        if (it != offers.end() && TICKCOUNT - it->second.started < 20000)
            return Notice(user, "That player has a pending invitation.");
        if (!++sequence) ++sequence;
        offers[peer] = {user, user->iCharacterID, peer->iCharacterID, state.clan, sequence, TICKCOUNT};
        Command offer;
        offer.action = Action::Offer;
        offer.token = sequence;
        STRINGFORMAT(offer.text, "%s invites you to join %s.", user->pcUserData->sCharacterData.szName, state.name);
        SENDPACKET(peer, &offer, TRUE);
        return Notice(user, "Clan invitation sent.");
    }
    if (request.action == Action::Join || request.action == Action::Decline)
    {
        auto it = offers.find(user);
        if (it == offers.end() || it->second.token != request.token) return;
        auto offer = it->second;
        offers.erase(it);
        if (TICKCOUNT - offer.started >= 20000 || user->iCharacterID != offer.recipient ||
            !Current(offer.from) || offer.from->iCharacterID != offer.sender)
            return Notice(user, "This clan invitation expired.");
        if (request.action == Action::Decline) return Notice(offer.from, "Clan invitation declined.");
        request.clan = offer.clan;
        request.target = offer.sender;
    }
    else if (request.action < Action::Create || request.action > Action::Disband) return;
    if (!Ready(state.edit, 500)) return Notice(user, "Please wait and try again.");
    if ((request.action == Action::Create || request.action == Action::Disband) && !AtNpc(user, state, request.token))
        return Notice(user, "Speak to the Clan Master to create or disband a clan.");
    if (request.action == Action::Create)
    {
        if (state.clan || request.clan) return Notice(user, "You already belong to a clan.");
        if (request.text[16] || strnlen(request.text, 17) < 3) return Notice(user, "Use 3 to 16 letters and numbers.");
        auto login = NETSERVER->GetLoginServerConnection();
        if (!login || !login->pcSocketData || !login->pcSocketData->bConnected) return Notice(user, "Clan creation is temporarily unavailable.");
        CreatePacket packet{};
        packet.iHeader = PKTHDR_NetClanCreate;
        packet.iLength = sizeof(packet);
        packet.object = user->GetID();
        packet.character = user->iCharacterID;
        STRINGCOPY(packet.name, request.text);
        NETSERVER->SendPacket(login->pcSocketData, &packet);
        return;
    }
    STRINGCOPY(request.text, "-");
    if (request.action != Action::Kick && request.action != Action::Transfer && request.action != Action::Join)
        request.target = 0;
    Change(user, request);
}

void Upload(User* user, Emblem& image)
{
    auto& state = sessions[user];
    if (!Current(user) || !state.leader || state.clan != image.id) return;
    if (!Ready(state.emblem, 5000)) return Notice(user, "Wait five seconds between emblem uploads.");
    Command request;
    request.action = Action::Upload;
    request.clan = image.id;
    STRINGCOPY(request.text, "-");
    Change(user, request, &image);
}
}
