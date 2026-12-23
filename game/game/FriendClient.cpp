#include "stdafx.h"
#include "FriendClient.h"
#include <map>

namespace FriendClient
{
using namespace FriendRequests;

namespace
{
    struct Invitation
    {
        std::string name;
        unsigned token = 0;
        DWORD started = 0;
        bool incoming = false;
    } current;

    struct ClassInfo { int job = 0; DWORD checked = 0; };
    struct CompareNames
    {
        bool operator()(const std::string& a, const std::string& b) const
        {
            return _stricmp(a.c_str(), b.c_str()) < 0;
        }
    };
    std::map<std::string, ClassInfo, CompareNames> classes;
    DWORD lastLookup = 0;
    DWORD lastSync = 0;
    int syncedPlayer = 0;

    bool Active()
    {
        if (TICKCOUNT - current.started > LifetimeMs + 3000) current = {};
        return !current.name.empty();
    }

    bool HasRoom(const char* name)
    {
        return MANAGEWINDOW->FindFriend(name) >= 0 || MANAGEWINDOW->FindFriend("") >= 0;
    }

    void Respond(Action action, unsigned token)
    {
        if (!SOCKETG || !SOCKETG->bConnected) return;
        Message response;
        response.action = action;
        response.token = token;
        SENDPACKETG(reinterpret_cast<Packet*>(&response), TRUE);
    }

    void Prompt(const Message& offer)
    {
        if (Active() || MESSAGEBOX->IsOpen() || INPUTBOX->IsOpen())
            return Respond(Busy, offer.token);
        if (!HasRoom(offer.name)) return Respond(Full, offer.token);
        current = {offer.name, offer.token, TICKCOUNT, true};
        MESSAGEBOX->SetBoxType(CMessageBox::BOXTYPEID_YesNo);
        MESSAGEBOX->SetTitle("Friend Request");
        MESSAGEBOX->SetDescription(FormatString("Add %s as a friend?", offer.name));
        MESSAGEBOX->SetEvent([token = offer.token](const UIEventArgs&) {
            if (!Active() || !current.incoming || current.token != token) return;
            Action action = MESSAGEBOX->GetType() ? Accept : Decline;
            if (action == Accept && !HasRoom(current.name.c_str())) action = Full;
            if (action != Accept) current = {};
            Respond(action, token);
        });
        MESSAGEBOX->SetAutoClose(PromptSeconds);
        MESSAGEBOX->Show();
    }
}

void Reset()
{
    current = {};
    classes.clear();
    lastLookup = 0;
    lastSync = 0;
    syncedPlayer = 0;
}

void Sync()
{
    if (Game::GetGameMode() != GAMEMODE_InGame || !UNITDATA || !UNITDATA->iID ||
        !UNITDATA->GetName()[0] || !SOCKETG || !SOCKETG->bConnected) return;
    const DWORD now = TICKCOUNT;
    if (syncedPlayer == UNITDATA->iID && now - lastSync < TIMER_STATUSWAIT) return;
    syncedPlayer = UNITDATA->iID;
    lastSync = now;
    Respond(SyncRemovals, 0);
}

void ConfirmRemoval(const char* name)
{
    if (!name || !*name || strnlen(name, 32) == 32 || MESSAGEBOX->IsOpen()) return;
    MESSAGEBOX->SetBoxType(CMessageBox::BOXTYPEID_YesNo);
    MESSAGEBOX->SetTitle("Remove friend");
    MESSAGEBOX->SetDescription(FormatString("End your friendship with %s?", name));
    MESSAGEBOX->SetEvent([target = std::string(name)](const UIEventArgs&) {
        if (!MESSAGEBOX->GetType() || MANAGEWINDOW->FindFriend(target.c_str()) < 0) return;
        if (!SOCKETG || !SOCKETG->bConnected)
        {
            TITLEBOX("Reconnect to remove a friend.");
            return;
        }
        Message request;
        request.action = Remove;
        STRINGCOPY(request.name, target.c_str());
        SENDPACKETG(reinterpret_cast<Packet*>(&request), TRUE);
    });
    MESSAGEBOX->Show();
}

bool WaitingFor(const char* name)
{
    return Active() && !_stricmp(current.name.c_str(), name);
}

void RequestFriend(const char* name)
{
    if (!name || !*name || strnlen(name, 32) == 32 || !UNITDATA || !_stricmp(name, UNITDATA->GetName())) return;
    if (!SOCKETG || !SOCKETG->bConnected) return;
    if (MANAGEWINDOW->FindFriend(name) >= 0) { TITLEBOX("Already on your friends list."); return; }
    if (!HasRoom(name)) { TITLEBOX("Your friends list is full."); return; }
    if (Active()) { TITLEBOX("A friend request is already pending."); return; }
    current = {name, 0, TICKCOUNT, false};
    Message request;
    STRINGCOPY(request.name, name);
    SENDPACKETG(reinterpret_cast<Packet*>(&request), TRUE);
}

void Receive(const Message& reply)
{
    if (Game::GetGameMode() != GAMEMODE_InGame || !UNITDATA || reply.name[31]) return;
    // Removals can arrive independently of a pending invitation. Only acknowledge
    // after applying the change, so a disconnect can safely replay the same update.
    if (reply.action == Removed && reply.name[0])
    {
        if (MANAGEWINDOW->FindFriend(reply.name) >= 0)
        {
            MANAGEWINDOW->RemoveFriend(reply.name);
            if (MANAGEWINDOW->FindFriend(reply.name) >= 0) return;
            if (!reply.token) TITLEBOX("Removed %s from your friends.", reply.name);
        }
        if (reply.token) Respond(AcknowledgeRemoval, reply.token);
        return;
    }
    if (reply.action == RemovalFailed)
    {
        TITLEBOX("Could not remove friend. Please try again.");
        return;
    }
    if (reply.action == Offer)
    {
        if (reply.token && reply.name[0]) Prompt(reply);
        return;
    }
    if (!Active()) return;
    if (reply.action == Pending)
    {
        if (!reply.token || current.token || !WaitingFor(reply.name)) return;
        current.token = reply.token;
        TITLEBOX("Friend request sent to %s.", reply.name);
        return;
    }
    if (reply.token != current.token) return;
    switch (reply.action)
    {
        case Added:
            if (!reply.token || !WaitingFor(reply.name)) return;
            classes[reply.name] = {reply.job, TICKCOUNT};
            if (MANAGEWINDOW->SaveAcceptedFriend(reply.name) >= 0)
                TITLEBOX("You and %s are now friends.", reply.name);
            else
                TITLEBOX("Could not save this friend.");
            break;
        case Decline: TITLEBOX("%s declined your friend request.", current.name.c_str()); break;
        case Busy: TITLEBOX("Player busy. Try again later."); break;
        case Full: TITLEBOX("Their friends list is full."); break;
        case Unavailable: TITLEBOX("Player unavailable on this server."); break;
        case Expired: TITLEBOX("Friend request expired."); break;
        default: return;
    }
    current = {};
}

// Look up only visible names. Key by name because rows move on each whisper or removal.
void Lookup(const char* const* names, int count)
{
    const DWORD now = TICKCOUNT;
    if (!SOCKETG || !SOCKETG->bConnected || (lastLookup && now - lastLookup < 750)) return;
    Profiles request;
    int n = 0;
    for (int i = 0; i < count && n < Rows; ++i)
    {
        auto& info = classes[names[i]];
        if (info.checked && now - info.checked < (info.job ? 300000u : 15000u)) continue;
        STRINGCOPY(request.rows[n].name, names[i]);
        info.checked = now;
        ++n;
    }
    if (!n) return;
    lastLookup = now;
    SENDPACKETG(reinterpret_cast<Packet*>(&request), TRUE);
}

void Receive(const Profiles& reply)
{
    for (const auto& row : reply.rows)
    {
        if (!row.name[0] || row.name[31] || row.job < 1 || row.job > 10) continue;
        auto found = classes.find(row.name);
        if (found != classes.end()) found->second = {row.job, TICKCOUNT};
    }
}

int Job(const char* name)
{
    auto found = classes.find(name);
    return found == classes.end() ? 0 : found->second.job;
}
}
