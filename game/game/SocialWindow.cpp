#include "stdafx.h"
#include "ClanClient.h"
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
unsigned clanNpcToken = 0;
int clanNpcId = 0, clanAtOpen = 0;
DWORD clanNpcOpened = 0;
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
    clanNpcToken = 0;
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
    Contact list[max(MAX_FRIENDS, MAX_RECENT_PLAYERS)]{};
    const int limit = tab == Recent ? MAX_RECENT_PLAYERS : MAX_FRIENDS;
    int count = 0, online = 0;
    for (int i = 0; i < limit; ++i)
    {
        const char* name = tab == Recent ? MANAGEWINDOW->RecentName(i) : MANAGEWINDOW->FriendName(i);
        const size_t capacity = 32;
        if (!*name || strnlen(name, capacity) == capacity) continue;
        const bool active = tab == Friends && MANAGEWINDOW->baFriendStatus[i];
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
            FormatString("%d online   /   %d friends", online, count), gold);
        if (!count)
        {
            Label({x+15,y+198,Width-30,32}, tab == Recent ? "No recent whispers" : "Your friends list is empty", pale, true, true);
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

void ClanRoster(int x, int y, bool click)
{
    using Op = NativeClans::Action;
    if (!click) ClanClient::Sync(true);
    if (!ClanClient::Loaded())
    {
        if (!click) Label({x,y+195,Width,32}, "Loading clan membership...", muted, true);
        return;
    }
    const auto& clan = ClanClient::Members();
    if (clanNpcToken)
    {
        auto npc = UNITDATABYID(clanNpcId);
        if (clan.clan != clanAtOpen || !npc || !npc->bActive || npc->iLoadedMapIndex != UNITDATA->iLoadedMapIndex ||
            TICKCOUNT - clanNpcOpened >= NativeClans::NpcTimeout ||
            !UNITDATA->sPosition.WithinXZDistance(&npc->sPosition, DISTANCE_XY_10_meters))
            clanNpcToken = 0;
    }
    if (!clan.clan)
    {
        if (!click)
        {
            Label({x,y+161,Width,36}, "You are not in a clan", gold, true, true);
            Label({x,y+201,Width,28}, clanNpcToken ? "Creating a clan costs 500,000 gold."
                : "Accept an invitation or visit a Clan Master to create a clan for 500,000 gold.", pale, true);
            if (clanNpcToken) Label({x,y+306,Width,28}, "Choose a name with 3 to 16 letters or numbers.", muted, true);
        }
        if (clanNpcToken && Action(click, {x+234,y+250,180,40}, "Create clan", mint))
            ClanClient::Ask(Op::Create, clanNpcToken);
        return;
    }

    const bool leader = ClanClient::Leader();
    constexpr int perPage = 6;
    int pages = max(1, (clan.count + perPage - 1) / perPage);
    page = max(0, min(page, pages-1));
    if (!click)
    {
        int online = 0;
        for (int i = 0; i < clan.count; ++i) online += clan.members[i].online;
        auto badge = ClanClient::Badge(clan.icon);
        if (badge) UI::ImageRender::Render(badge->sTexture.pcD3DTexture, x+21, y+101, 32, 32, 0, 0, -1, 1.0f);
        Label({x+66,y+94,260,24}, clan.name, gold, false, true);
        Label({x+66,y+117,260,22}, FormatString("%d online   /   %d members", online, clan.count), muted);
    }
    if (leader)
    {
        if (Action(click, {x+363,y+101,122,32}, "Invite player", mint)) ClanClient::Ask(Op::Invite);
        if (Action(click, {x+491,y+101,137,32}, "Upload emblem")) ClanClient::ChooseEmblem();
    }
    else if (!click) Label({x+336,y+101,290,32}, FormatString("Leader   %s", clan.leader), gold, true);

    for (int row = 0; row < perPage && page*perPage+row < clan.count; ++row)
    {
        const auto& member = clan.members[page*perPage+row];
        const int top = y+144+row*44;
        const bool self = !_stricmp(member.name, UNITDATA->GetName());
        const bool chief = !_stricmp(member.name, clan.leader);
        if (!click)
        {
            Fill({x+14,top,Width-28,42}, row%2 ? 0xFF192F40 : 0xFF152838);
            Portrait(member.job, x+21, top+4);
            Label({x+66,top,178,22}, member.name, self ? mint : pale);
            Label({x+66,top+20,175,20}, FormatString("Lv. %d   %s", member.level, chief ? "Leader" : "Member"), chief ? gold : muted);
            Label({x+242,top,64,42}, member.online ? "Online" : "Offline", member.online ? mint : offlineRed);
        }
        if (self)
        {
            if (!click) Label({x+524,top,102,42}, "You", gold, true);
            continue;
        }
        if (Action(click, {x+308,top+6,76,30}, "Whisper")) { Whisper(member.name); return; }
        Rectangle2D friendBox(x+389,top+6,92,30);
        if (MANAGEWINDOW->FindFriend(member.name) >= 0 || FriendClient::WaitingFor(member.name))
        {
            if (!click) Label(friendBox, FriendClient::WaitingFor(member.name) ? "Pending" : "Friends", mint, true);
        }
        else if (Action(click, friendBox, "Add friend")) AddFriend(member.name);
        if (leader)
        {
            if (Action(click, {x+486,top+6,82,30}, "Promote")) ClanClient::Confirm(Op::Transfer, &member);
            if (Action(click, {x+573,top+6,54,30}, "Kick", coral)) ClanClient::Confirm(Op::Kick, &member);
        }
        else if (member.online && Action(click, {x+486,top+6,141,30}, "Invite to party")) Invite(member.name);
    }
    if (!leader && Action(click, {x+18,y+422,126,30}, "Leave clan", coral)) ClanClient::Confirm(Op::Leave);
    if (leader && clan.count == 1)
    {
        if (clanNpcToken && Action(click, {x+18,y+422,126,30}, "Disband", coral))
            ClanClient::Confirm(Op::Disband, nullptr, clanNpcToken);
        if (!clanNpcToken && !click)
            Label({x+18,y+422,295,30}, "Visit a Clan Master to disband.", muted);
    }
    if (leader && !click && (clan.count != 1 || clanNpcToken)) Label({x+166,y+422,296,30}, "Emblem   PNG, JPG or BMP   /   32 x 32", muted);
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
            if (tab != Clan) clanNpcToken = 0;
            page = 0;
            return;
        }
        if (!click && tab == i) Fill({button.iX,button.iY+32,button.iWidth,2}, mint);
    }
    if (tab == Party) PartyRoster(x, y, click);
    else if (tab == Clan) ClanRoster(x, y, click);
    else Contacts(x, y, click);
}
}

void __cdecl Toggle()
{
    if (!Available()) return;
    if (open) Close();
    else Show(PARTYHANDLER->GetPartyData().iMembersCount > 0 ? Party : Friends);
}

void OpenClan(int npcId, unsigned token)
{
    if (!Available() || !token) return;
    Show(Clan);
    clanNpcId = npcId;
    clanAtOpen = ClanClient::Members().clan;
    clanNpcToken = token;
    clanNpcOpened = TICKCOUNT;
}

void Close()
{
    clanNpcToken = 0;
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
