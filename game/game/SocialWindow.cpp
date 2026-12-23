#include "stdafx.h"
#include "FriendClient.h"
#include "SocialWindow.h"
#include "AutoPlay.h"
#include "HudPanel.h"

namespace SocialWindow
{
namespace
{
using namespace HudPanel;
enum Tab { Friends, Party, Recent, Clan };
constexpr int Rows = FriendRequests::Rows;
constexpr int Width = 648, Height = 466;
constexpr DWORD coral = 0xFFFFB6A0;
constexpr DWORD offlineRed = 0xFFFF6068;
bool open = false, capture = false;
Tab tab = Friends;
int page = 0;

Rectangle2D Box()
{
    return {(RESOLUTION_WIDTH - Width) / 2, max(0, (RESOLUTION_HEIGHT - Height) / 2 - 18), Width, Height};
}

bool Available()
{
    return Game::GetGameMode() == GAMEMODE_InGame && UNITDATA && UNITDATA->iID &&
        !MESSAGEBOX->IsOpen() && !INPUTBOX->IsOpen();
}

void Show(Tab selected)
{
    QUESTBOOKHANDLER->Close();
    AutoPlay::ClosePanels();
    open = true;
    tab = selected;
    page = 0;
}

void Whisper(const char* name)
{
    CHATBOX->GetWindow()->Show();
    CHATBOX->OnEnableChatBox();
    CHATBOX->SetInputFieldText(FormatString("/:%s ", name));
    Close();
}

void Invite(const char* name)
{
    for (int i = 0; i < MAX_UNITS; ++i)
    {
        auto& player = UNITGAME->pcaUnitData[i];
        if (!player.bActive || !player.iID || !player.IsPlayer() ||
            player.iLoadedMapIndex != UNITDATA->iLoadedMapIndex || _stricmp(player.GetName(), name))
            continue;
        if (PARTYHANDLER->IsPartyMember(player.iID) || PARTYHANDLER->IsRaidMember(player.iID))
        {
            TITLEBOX("This player is already in your group.");
            return;
        }
        PacketRequestParty request(player.iID);
        PARTYHANDLER->ProcessPacket(&request);
        return;
    }
    TITLEBOX("Move closer to the player to send an invitation.");
}

// Draw and hit-test the same rectangles, including after resolution changes.
bool Action(bool click, Rectangle2D r, const char* text, DWORD color = pale)
{
    if (!click) Button(r, text, color == mint, color);
    return click && Hover(r);
}

void Contacts(int x, int y, bool click)
{
    struct Contact { const char* name; bool online; int slot; };
    Contact list[max(MAX_FRIENDS, MAX_CLANMEMBERS)]{};
    const int limit = tab == Clan ? MAX_CLANMEMBERS : tab == Recent ? MAX_RECENT_PLAYERS : MAX_FRIENDS;
    int count = 0, online = 0;
    for (int i = 0; i < limit; ++i)
    {
        const char* name = tab == Clan ? MANAGEWINDOW->ClanName(i) :
            tab == Recent ? MANAGEWINDOW->RecentName(i) : MANAGEWINDOW->FriendName(i);
        const size_t capacity = tab == Clan ? 30 : 32;
        if (!*name || strnlen(name, capacity) == capacity) continue;
        const bool active = tab == Clan ? MANAGEWINDOW->baClanMemberStatus[i] :
            tab == Friends && MANAGEWINDOW->baFriendStatus[i];
        list[count++] = {name, active, i};
        if (active) ++online;
    }
    const int pages = max(1, (count + Rows - 1) / Rows);
    page = max(0, min(page, pages - 1));
    const auto& party = PARTYHANDLER->GetPartyData();
    const bool canInvite = !party.iMembersCount || (party.saMembers[0].sData.iID == UNITDATA->iID &&
        party.iMembersCount < MAX_PARTY_MEMBERS);
    if (!click)
    {
        Label({x+22,y+89,285,30}, tab == Recent ? "RECENT WHISPERS" :
            FormatString("%d online   /   %d %s", online, count, tab == Clan ? "clan members" : "friends"), gold);
        if (!count)
        {
            Label({x+15,y+198,Width-30,32}, tab == Clan ? "No clan members to display" :
                tab == Recent ? "No recent whispers" : "Your friends list is empty", pale, true, true);
            if (tab != Clan)
                Label({x+15,y+232,Width-30,28}, tab == Recent ? "Players you whisper will appear here." :
                    "Select a player and choose Add Friend, or add someone from Recent.", muted, true);
        }
    }

    const int visible = min(Rows, count - page * Rows);
    if (!click)
    {
        const char* names[Rows];
        for (int i = 0; i < visible; ++i) names[i] = list[page * Rows + i].name;
        FriendClient::Lookup(names, visible);
    }
    for (int row = 0; row < visible; ++row)
    {
        const auto& person = list[page * Rows + row];
        const int top = y + 120 + row * 42;
        const bool self = !_stricmp(person.name, UNITDATA->GetName());
        if (!click)
        {
            Fill({x+14,top,Width-28,40}, row % 2 ? 0xFF192F40 : 0xFF152838);
            const DWORD status = person.online ? mint : offlineRed;
            const int job = FriendClient::Job(person.name);
            if (job) Portrait(job, x+21, top+3);
            else
            {
                Fill({x+21,top+3,34,34}, 0xFF243D50);
                Label({x+21,top+3,34,34}, FormatString("%.1s", person.name), gold, true, true);
            }
            Label({x+66,top,166,40}, person.name, pale);
            if (tab == Recent && job)
                Label({x+235,top,102,40}, GetCharacterClassStringByFlag(CharacterClassToClassFlag((ECharacterClass)job)), muted);
            if (tab != Recent)
            {
                if (tab == Friends) MANAGEWINDOW->RefreshFriendStatus(person.slot);
                Fill({x+238,top+17,7,7}, status);
                Label({x+253,top,80,40}, person.online ? "Online" : "Offline", status);
            }
        }
        if (self)
        {
            if (!click) Label({x+524,top,102,40}, "You", gold, true);
            continue;
        }
        if (Action(click, {x+339,top+5,90,30}, "Whisper"))
        {
            Whisper(person.name);
            return;
        }
        if (canInvite && Action(click, {x+435,top+5,82,30}, "Invite"))
            Invite(person.name);
        Rectangle2D change(x+523,top+5,103,30);
        if (tab == Friends)
        {
            if (Action(click, change, "Remove", coral)) FriendClient::ConfirmRemoval(person.name);
        }
        else if (MANAGEWINDOW->FindFriend(person.name) >= 0)
        {
            if (!click) Label(change, "Friends", mint, true);
        }
        else if (FriendClient::WaitingFor(person.name))
        {
            if (!click) Label(change, "Pending", gold, true);
        }
        else if (Action(click, change, "Add Friend", mint))
        {
            AddFriend(person.name);
            return;
        }
    }

    auto* target = HUDHANDLER->GetTargetUnitData();
    if (target && target->IsPlayer() && target->iID && target->iID != UNITDATA->iID)
    {
        if (!click) Label({x+20,y+422,206,30}, target->GetName(), pale);
        if (FriendClient::WaitingFor(target->GetName()))
        {
            if (!click) Label({x+232,y+422,112,30}, "Pending", gold, true);
        }
        else if (MANAGEWINDOW->FindFriend(target->GetName()) < 0 &&
            Action(click, {x+232,y+422,112,30}, "Add Friend", mint))
            AddFriend(target->GetName());
    }
    else if (!click)
        Label({x+20,y+422,428,30}, "Select a player in the world to add a friend.", muted);

    if (pages > 1)
    {
        if (!click) Label({x+506,y+422,84,30}, FormatString("%d / %d", page+1, pages), pale, true);
        if (page > 0 && Action(click, {x+470,y+422,34,30}, "<")) --page;
        if (page+1 < pages && Action(click, {x+592,y+422,34,30}, ">")) ++page;
    }
}

void ResourceBar(int x, int y, const CurMax& value, DWORD color)
{
    Fill({x,y,112,5}, 0xFF0D1925);
    if (value.sMax > 0 && value.sCur > 0)
        Fill({x,y,min(112, 112 * value.sCur / value.sMax),5}, color);
}

void PartyRoster(int x, int y, bool click)
{
    const auto& party = PARTYHANDLER->GetPartyData();
    if (party.iMembersCount < 1)
    {
        if (!click)
        {
            Label({x,y+171,Width,34}, "You are playing solo", pale, true, true);
            Label({x,y+207,Width,30}, "Invite a nearby player from Friends or look for a group.", muted, true);
        }
        if (Action(click, {x+244,y+255,160,36}, "Open Party Finder", mint)) AutoPlay::OpenFinder();
        return;
    }
    const bool leader = party.saMembers[0].sData.iID == UNITDATA->iID;
    if (!click)
    {
        Label({x+22,y+89,260,30}, FormatString("%d / %d members     %s", party.iMembersCount,
            MAX_PARTY_MEMBERS, GetPartyMode(party.eMode)), gold);
        Label({x+286,y+89,112,30}, "HP / MP", muted, true);
    }
    for (int i = 0; i < party.iMembersCount && i < MAX_PARTY_MEMBERS; ++i)
    {
        const auto& member = party.saMembers[i];
        const auto& data = member.sData;
        const bool self = data.iID == UNITDATA->iID;
        const int top = y + 120 + i * 49;
        if (!click)
        {
            Fill({x+14,top,Width-28,47}, self ? 0xFF204144 : i % 2 ? 0xFF192F40 : 0xFF152838);
            Portrait(member.cCharacterClass, x+22, top+6);
            Label({x+66,top+2,145,22}, member.szCharacterName, self ? mint : pale);
            const char* job = GetCharacterClassStringByFlag(CharacterClassToClassFlag((ECharacterClass)member.cCharacterClass));
            Label({x+66,top+23,145,21}, FormatString("Lv. %d   %s", data.sLevel, job), muted);
            Label({x+210,top,70,47}, i == 0 ? "Leader" : self ? "You" : "", gold, true);
            ResourceBar(x+286,top+15,data.sHP,0xFFED8479);
            ResourceBar(x+286,top+26,data.sMP,0xFF77BBEF);
        }
        if (self) continue;
        if (leader)
        {
            if (Action(click, {x+414,top+8,120,31}, "Make leader")) PARTYWINDOW->ConfirmAction(PARTYACTION_Delegate, i);
            if (Action(click, {x+540,top+8,86,31}, "Kick", coral)) PARTYWINDOW->ConfirmAction(PARTYACTION_Kick, i);
        }
        else if (Action(click, {x+522,top+8,104,31}, "Whisper"))
            Whisper(member.szCharacterName);
    }
    if (Action(click, {x+16,y+422,124,30}, "Party Finder", mint)) AutoPlay::OpenFinder();
    if (leader)
    {
        if (Action(click, {x+150,y+422,132,30}, "Change mode")) PARTYWINDOW->ConfirmAction(PARTYACTION_ChangeMode);
        if (Action(click, {x+380,y+422,118,30}, "Disband", coral)) PARTYWINDOW->ConfirmAction(PARTYACTION_DisbandParty);
    }
    if (Action(click, {x+508,y+422,118,30}, "Leave party", coral)) PARTYWINDOW->ConfirmAction(PARTYACTION_Leave);
}

void Panel(bool click)
{
    const auto box = Box();
    const int x = box.iX, y = box.iY;
    if (!click)
    {
        Fill({x+4,y+5,Width,Height}, 0x80000000);
        Fill(box, 0xFFAD8A52);
        Fill({x+1,y+1,Width-2,Height-2}, 0xFC101E2B);
        Fill({x+2,y+2,Width-4,40}, 0xFF162C3A);
        Label({x+18,y+5,245,32}, "FRIENDS & PARTY", gold, false, true);
        Label({x+478,y+5,122,32}, "D   /   Esc", muted, true);
        Fill({x+14,y+414,Width-28,1}, 0xFF304A5B);
    }
    if (Action(click, {x+Width-41,y+10,25,24}, "X")) { Close(); return; }
    const char* titles[] = {"Friends", "Party", "Recent", "Clan"};
    for (int i = 0; i < _countof(titles); ++i)
    {
        Rectangle2D button(x+14+i*156,y+51,152,34);
        if (Action(click, button, titles[i], tab == i ? mint : pale))
        {
            tab = static_cast<Tab>(i);
            page = 0;
            return;
        }
        if (!click && tab == i) Fill({button.iX,button.iY+32,button.iWidth,2}, mint);
    }
    if (tab == Party) PartyRoster(x, y, click);
    else Contacts(x, y, click);
}
}

void __cdecl Toggle()
{
    if (!Available()) return;
    if (open) Close();
    else Show(PARTYHANDLER->GetPartyData().iMembersCount > 0 ? Party : Friends);
}

void Close()
{
    open = false;
}

void AddFriend(const char* name)
{
    if (!Available()) return;
    FriendClient::RequestFriend(name);
}

void Render()
{
    if (open && Available()) Panel(false);
}

bool OnKeyPress(CKeyboard* keyboard)
{
    if (keyboard->GetEvent() != KeyDown || (keyboard->GetKey() != 'D' && keyboard->GetKey() != VK_ESCAPE))
        return false;
    if (Game::GetGameMode() != GAMEMODE_InGame || CHATBOX->IsInputFieldActive()) return false;
    if (!Available()) return keyboard->GetKey() == 'D';
    if (keyboard->GetKey() == 'D') { Toggle(); return true; }
    if (keyboard->GetKey() == VK_ESCAPE && open) { Close(); return true; }
    return false;
}

bool OnMouseClick(CMouse* mouse)
{
    const auto event = mouse->GetEvent();
    if (event == EMouseEvent::ClickUpL && capture) { capture = false; return true; }
    if (!open || !Available() || !Hover(Box())) return false;
    if (event == EMouseEvent::ClickDownL) { capture = true; Panel(true); }
    return true;
}

bool OnMouseScroll(CMouse* mouse)
{
    if (!open || !Available() || !Hover(Box())) return false;
    if (tab != Party) page -= mouse->GetDistance();
    return true;
}
}
