#include "stdafx.h"
#include "FriendRequestServer.h"
#include <map>
#include <algorithm>

namespace FriendRequests
{
namespace
{
    // User slots can be reused after a logout. Bind each end to its original session.
    struct Player
    {
        User* user;
        int id, character;
        std::string name;

        explicit Player(User* u) : user(u), id(u->GetID()), character(u->iCharacterID),
            name(u->pcUserData->sCharacterData.szName) {}

        bool Connected() const
        {
            return user->IsValidAndInGame() && user->GetID() == id && user->iCharacterID == character &&
                name == user->pcUserData->sCharacterData.szName;
        }
    };

    struct Invitation
    {
        Player from, to;
        unsigned token;
        DWORD started;
    };

    struct Cooldowns { DWORD invite = 0, lookup = 0, removal = 0, sync = 0, online = 0; };
    std::map<User*, Cooldowns> cooldowns;
    std::vector<Invitation> invitations;
    unsigned sequence = 0;

    User* Find(const char* name)
    {
        auto* data = UserServer::GetUserdata(name);
        User* user = data ? USERDATATOUSER(data) : nullptr;
        return user && user->IsValidAndInGame() && user->iCharacterID > 0 ? user : nullptr;
    }

    void Send(User* user, Action action, unsigned token = 0, const Player* other = nullptr)
    {
        Message reply;
        reply.action = action;
        reply.token = token;
        if (other)
        {
            STRINGCOPY(reply.name, other->name.c_str());
            if (action == Added || action == Offer || action == Pending)
                reply.job = other->user->pcUserData->sCharacterData.iClass;
        }
        SENDPACKET(user, &reply, TRUE);
    }

    // The native roster is local. Persist the peer's update before confirming the
    // caller's edit. A deleted character has no peer roster to update.
    bool QueueRemoval(User* user, const char* name)
    {
        auto db = SQLCONNECTION(DATABASEID_UserDB_LocalServer_Misc);
        if (!db || !db->Open()) return false;
        int actor = user->iCharacterID;
        char target[32];
        STRINGCOPY(target, name);
        const bool saved = db->Prepare(
            "INSERT INTO dbo.FriendRemoval (RecipientID, FriendID, FriendName) "
            "SELECT peer.ID, actor.ID, actor.Name FROM dbo.CharacterInfo actor CROSS JOIN dbo.CharacterInfo peer "
            "WHERE actor.ID=? AND peer.Name=? AND actor.ID<>peer.ID AND NOT EXISTS "
            "(SELECT 1 FROM dbo.FriendRemoval WITH (UPDLOCK,HOLDLOCK) WHERE RecipientID=peer.ID AND FriendID=actor.ID)")
            && db->BindParameterInput(1, PARAMTYPE_Integer, &actor)
            && db->BindParameterInput(2, PARAMTYPE_String, target)
            && db->Execute();
        db->Close();
        return saved;
    }

    void DeliverRemovals(User* user)
    {
        auto db = SQLCONNECTION(DATABASEID_UserDB_LocalServer_Misc);
        if (!db || !db->Open()) return;
        int recipient = user->iCharacterID;
        std::vector<Message> pending;
        if (db->Prepare("SELECT TOP (100) RemovalID, FriendName FROM dbo.FriendRemoval WHERE RecipientID=? ORDER BY RemovalID")
            && db->BindParameterInput(1, PARAMTYPE_Integer, &recipient) && db->Execute())
        {
            while (db->Fetch())
            {
                Message reply;
                reply.action = Removed;
                if (db->GetData(1, PARAMTYPE_Integer, &reply.token) &&
                    db->GetData(2, PARAMTYPE_String, reply.name, sizeof(reply.name)))
                    pending.push_back(reply);
            }
        }
        db->Close();
        for (auto& reply : pending) SENDPACKET(user, &reply, TRUE);
    }

    void Acknowledge(User* user, unsigned token)
    {
        auto db = SQLCONNECTION(DATABASEID_UserDB_LocalServer_Misc);
        if (!db || !db->Open()) return;
        int recipient = user->iCharacterID;
        if (db->Prepare("DELETE FROM dbo.FriendRemoval WHERE RecipientID=? AND RemovalID=?")
            && db->BindParameterInput(1, PARAMTYPE_Integer, &recipient)
            && db->BindParameterInput(2, PARAMTYPE_Integer, &token))
            db->Execute();
        db->Close();
    }

    bool ClearRemovals(int a, int b)
    {
        auto db = SQLCONNECTION(DATABASEID_UserDB_LocalServer_Misc);
        if (!db || !db->Open()) return false;
        const bool cleared = db->Prepare("DELETE FROM dbo.FriendRemoval WHERE "
            "(RecipientID=? AND FriendID=?) OR (RecipientID=? AND FriendID=?)")
            && db->BindParameterInput(1, PARAMTYPE_Integer, &a)
            && db->BindParameterInput(2, PARAMTYPE_Integer, &b)
            && db->BindParameterInput(3, PARAMTYPE_Integer, &b)
            && db->BindParameterInput(4, PARAMTYPE_Integer, &a)
            && db->Execute();
        db->Close();
        return cleared;
    }

    bool Involved(User* user)
    {
        for (const auto& item : invitations)
            if (item.from.user == user || item.to.user == user) return true;
        return false;
    }
}

void Handle(User* user, const Message& message)
{
    const DWORD now = TICKCOUNT;
    if (message.action == SyncRemovals)
    {
        auto& last = cooldowns[user].sync;
        if (last && now - last < 5000) return;
        last = now;
        return DeliverRemovals(user);
    }
    if (message.action == AcknowledgeRemoval)
    {
        if (message.token) Acknowledge(user, message.token);
        return;
    }
    if (message.action == Remove)
    {
        if (!message.name[0] || message.name[31] || message.token ||
            !_stricmp(message.name, user->pcUserData->sCharacterData.szName)) return;
        auto& last = cooldowns[user].removal;
        if (last && now - last < 500) return Send(user, RemovalFailed);
        last = now;
        if (!QueueRemoval(user, message.name)) return Send(user, RemovalFailed);

        Message reply;
        reply.action = Removed;
        STRINGCOPY(reply.name, message.name);
        SENDPACKET(user, &reply, TRUE);
        if (User* peer = Find(message.name)) DeliverRemovals(peer);
        return;
    }
    if (message.action == Request)
    {
        if (!message.name[0] || message.name[31] || message.token) return;
        auto& last = cooldowns[user].invite;
        if ((last && now - last < 3000) || Involved(user))
            return Send(user, Busy);
        last = now;
        User* target = Find(message.name);
        if (!target || target == user || target->pcUserData->bHideMode || user->pcUserData->bHideMode)
            return Send(user, Unavailable);
        if (Involved(target)) return Send(user, Busy);

        if (!++sequence) ++sequence;
        invitations.push_back({Player(user), Player(target), sequence, now});
        const auto& item = invitations.back();
        Send(user, Pending, item.token, &item.to);
        Send(target, Offer, item.token, &item.from);
        return;
    }

    if (message.action != Accept && message.action != Decline && message.action != Busy && message.action != Full)
        return;
    for (auto it = invitations.begin(); it != invitations.end(); ++it)
    {
        if (it->to.user != user || it->token != message.token) continue;
        const Invitation item = *it;
        invitations.erase(it);
        if (!item.to.Connected() || !item.from.Connected() || now - item.started >= LifetimeMs)
        {
            if (item.from.Connected()) Send(item.from.user, Expired, item.token);
            if (item.to.Connected()) Send(item.to.user, Expired, item.token);
            return;
        }
        if (message.action != Accept)
            return Send(item.from.user, message.action, item.token, &item.to);

        // A fresh mutual acceptance supersedes any unacknowledged removal.
        if (!ClearRemovals(item.from.character, item.to.character))
        {
            Send(item.from.user, Unavailable, item.token);
            Send(item.to.user, Unavailable, item.token);
            return;
        }
        // Ignore all client-provided names and classes on replies.
        Send(item.from.user, Added, item.token, &item.to);
        Send(item.to.user, Added, item.token, &item.from);
        return;
    }
}

void Tick()
{
    const DWORD now = TICKCOUNT;
    for (auto it = invitations.begin(); it != invitations.end(); )
    {
        if (now - it->started < LifetimeMs && it->from.Connected() && it->to.Connected())
        {
            ++it;
            continue;
        }
        if (it->from.Connected()) Send(it->from.user, Expired, it->token);
        if (it->to.Connected()) Send(it->to.user, Expired, it->token);
        it = invitations.erase(it);
    }
}

void Disconnect(User* user)
{
    cooldowns.erase(user);
    for (auto it = invitations.begin(); it != invitations.end(); ++it)
    {
        if (it->from.user != user && it->to.user != user) continue;
        const auto& peer = it->from.user == user ? it->to : it->from;
        if (peer.Connected()) Send(peer.user, Expired, it->token);
        invitations.erase(it);
        return;
    }
}

bool OnlineListReady(User* user)
{
    const DWORD now = TICKCOUNT;
    auto& last = cooldowns[user].online;
    if (last && now - last < 250) return false;
    last = now;
    return true;
}

void Lookup(User* user, const Profiles& request)
{
    const DWORD now = TICKCOUNT;
    auto& last = cooldowns[user].lookup;
    if (last && now - last < 500) return;
    last = now;
    Profiles result;
    for (int i = 0; i < Rows; ++i)
    {
        const char* name = request.rows[i].name;
        if (!name[0] || name[31]) continue;
        auto& row = result.rows[i];
        STRINGCOPY(row.name, name);
        User* player = Find(name);
        row.job = player ? player->pcUserData->sCharacterData.iClass :
            CHARACTERSERVER->SQLGetCharacterClass(row.name);
    }
    SENDPACKET(user, &result, TRUE);
}
}

namespace OnlinePlayers
{
void Handle(User* user, const Request& request)
{
    if (request.page < 0 || request.job < 0 || request.job >= Classes || !FriendRequests::OnlineListReady(user)) return;
    Result result;
    result.job = request.job;
    result.nearLevel = request.nearLevel != 0;
    const int level = user->pcUserData->sCharacterData.iLevel;

    std::vector<User*> players;
    for (UINT i = 0; i < USERSERVER->uUsersInGame; ++i)
    {
        User* other = USERSERVER->pcaUserInGame[i];
        if (!other || !other->IsValidAndInGame() || other->iCharacterID <= 0 || other->pcUserData->bHideMode) continue;
        const auto& data = other->pcUserData->sCharacterData;
        if (data.iClass < 1 || data.iClass >= Classes) continue;
        ++result.online;
        if (result.nearLevel && abs(data.iLevel - level) > LevelRange) continue;
        ++result.counts[0];
        ++result.counts[data.iClass];
        if (!request.job || data.iClass == request.job) players.push_back(other);
    }
    std::sort(players.begin(), players.end(), [](User* a, User* b)
    {
        const auto& x = a->pcUserData->sCharacterData;
        const auto& y = b->pcUserData->sCharacterData;
        return x.iLevel != y.iLevel ? x.iLevel > y.iLevel : _stricmp(x.szName, y.szName) < 0;
    });
    const auto self = std::find(players.begin(), players.end(), user);
    if (self != players.end()) result.rank = int(self - players.begin()) + 1;
    result.total = int(players.size());
    result.page = min(request.page, max(0, result.total - 1) / Rows);
    for (int i = 0, n = result.page * Rows; i < Rows && n < result.total; ++i, ++n)
    {
        const auto& data = players[n]->pcUserData->sCharacterData;
        auto& row = result.rows[i];
        row.id = players[n]->GetID();
        row.level = data.iLevel;
        row.job = data.iClass;
        STRINGCOPY(row.name, data.szName);
    }
    SENDPACKET(user, &result, TRUE);
}
}
