#include "stdafx.h"
#include "ClanClient.h"
#include "FriendClient.h"
#include "SocialWindow.h"
#include "AutoPlay.h"
#include "HudPanel.h"
#include "../../shared/OnlinePlayers.h"

namespace SocialWindow
{
namespace
{
using namespace HudPanel;
enum Tab { Friends, Online, Party, Recent, Clan };
constexpr int Rows = FriendRequests::Rows;
constexpr int Width = 720, Height = 492;
constexpr DWORD coral = 0xFFFFB6A0;
constexpr DWORD offlineRed = 0xFFFF6068;
bool open = false, capture = false, dragging = false;
int panelX = -1, panelY = -1, dragX = 0, dragY = 0;
Tab tab = Friends;
unsigned clanNpcToken = 0;
int clanNpcId = 0, clanAtOpen = 0;
DWORD clanNpcOpened = 0;
int page = 0;

// Filters of the Online tab, the last list received and the request in progress.
struct OnlineState
{
    int job = 0;
    bool nearLevel = false, received = false;
    int askedPage = -1, askedJob = 0;
    bool askedNear = false, answered = false;
    DWORD askedAt = 0;
    OnlinePlayers::Result data;
} players;

Rectangle2D Box()
{
    if (panelX < 0 || panelY < 0)
    {
        panelX = (RESOLUTION_WIDTH - Width) / 2;
        panelY = (RESOLUTION_HEIGHT - Height) / 2 - 18;
    }
    panelX = max(0, min(panelX, max(0, RESOLUTION_WIDTH - Width)));
    panelY = max(0, min(panelY, max(0, RESOLUTION_HEIGHT - Height)));
    return {panelX, panelY, Width, Height};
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
    players.askedPage = -1;
}

void Whisper(const char* name)
{
    CHATBOX->GetWindow()->Show();
    CHATBOX->OnEnableChatBox();
    CHATBOX->SetInputFieldText(FormatString("/:%s ", name));
    Close();
}

// Only players on the same map can be invited to a party.
UnitData* Nearby(const char* name)
{
    for (int i = 0; i < MAX_UNITS; ++i)
    {
        auto& player = UNITGAME->pcaUnitData[i];
        if (player.bActive && player.iID && player.IsPlayer() &&
            player.iLoadedMapIndex == UNITDATA->iLoadedMapIndex && !_stricmp(player.GetName(), name))
            return &player;
    }
    return nullptr;
}

void Invite(const char* name)
{
    auto* player = Nearby(name);
    if (!player) TITLEBOX("Move closer to the player to send an invitation.");
    else if (PARTYHANDLER->IsPartyMember(player->iID) || PARTYHANDLER->IsRaidMember(player->iID))
        TITLEBOX("This player is already in your group.");
    else
    {
        PacketRequestParty request(player->iID);
        PARTYHANDLER->ProcessPacket(&request);
    }
}

// Draw and hit-test the same rectangles, including after resolution changes.
enum Look { Plain, Faded, Primary, Danger };
bool Action(bool click, Rectangle2D r, const char* text, Look look = Plain)
{
    const bool lit = Hover(r);
    if (click) return lit;
    Rounded(r, look == Primary ? (lit ? 0xFF2A8877 : 0xFF1D6658) :
        look == Danger && lit ? 0xFF9A4B42 : lit ? 0xFF406075 : 0xFF2B4659);
    Caption(r, text, look == Primary ? 0xFFE6FFF5 : look == Danger ? coral : look == Faded && !lit ? 0xFF8FA5B2 : pale, DT_CENTER);
    return false;
}

void Pill(Rectangle2D r, const char* text, DWORD color, DWORD textColor)
{
    Rounded(r, color);
    Caption(r, text, textColor, DT_CENTER);
}

void Row(Rectangle2D r, bool bright)
{
    Rounded(r, bright ? (Hover(r) ? 0xFF26535A : 0xFF1C3F43) : Hover(r) ? rowHover : rowColor);
}

void Status(int x, int middle, bool online)
{
    const DWORD color = online ? mint : offlineRed;
    Rounded({x, middle - 4, 8, 8}, color);
    Caption({x + 14, middle - 10, 50, 20}, online ? "Online" : "Offline", color);
}

const char* ClassName(int job)
{
    return GetCharacterClassStringByFlag(CharacterClassToClassFlag((ECharacterClass)job));
}

// Portrait, name and a line below it. The name is centered without that line.
void Person(Rectangle2D r, int job, const char* name, const char* detail, bool self)
{
    const int top = r.iY + (r.iHeight - 34) / 2;
    if (job) Portrait(job, r.iX + 6, top);
    else
    {
        Rounded({r.iX + 6, top, 34, 34}, trackColor);
        const char initial[] = { *name, 0 }; // FormatString would overwrite the caller's detail
        Label({r.iX + 6, top, 34, 34}, initial, gold, true, true);
    }
    const DWORD color = self ? mint : pale;
    if (!detail) { Label({r.iX + 50, r.iY, 180, r.iHeight}, name, color); return; }
    Caption({r.iX + 50, r.iY + r.iHeight / 2, 180, 18}, detail);
    Label({r.iX + 50, r.iY + r.iHeight / 2 - 19, 180, 20}, name, color);
}

void Empty(int x, int y, const char* title, const char* note)
{
    Label({x + 26, y, Width - 52, 30}, title, gold, true, true);
    Label({x + 26, y + 32, Width - 52, 24}, note, muted, true);
}

void Pager(int x, int y, int pages, bool click)
{
    if (pages < 2) return;
    if (!click) Caption({x + 620, y + 442, 44, 26}, FormatString("%d / %d", page + 1, pages), pale, DT_CENTER);
    if (Action(click, {x + 590, y + 442, 28, 26}, "<", page > 0 ? Plain : Faded) && page > 0) --page;
    else if (Action(click, {x + 666, y + 442, 28, 26}, ">", page + 1 < pages ? Plain : Faded) && page + 1 < pages) ++page;
}

// Shows where a request stands, or offers to send one.
void Friendship(bool click, Rectangle2D r, const char* name)
{
    const char* state = MANAGEWINDOW->FindFriend(name) >= 0 ? "Friends" : FriendClient::WaitingFor(name) ? "Pending" : nullptr;
    if (!state)
    {
        if (Action(click, r, "Add friend", Primary)) AddFriend(name);
    }
    else if (!click) Caption(r, state, *state == 'P' ? gold : mint, DT_CENTER);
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
        Card({x + 16, y + 92, Width - 32, 334}, tab == Recent ? "RECENT WHISPERS" : "FRIENDS",
            !count ? nullptr : tab == Recent ? "Latest players you whispered with" :
            FormatString("%d of %d online", online, count));
        if (!count)
        {
            if (tab == Recent) Empty(x, y + 220, "No recent whispers", "Players you whisper will appear here.");
            else Empty(x, y + 220, "Your friends list is empty", "Select a player in the world, or add someone from Recent.");
        }
    }

    const int visible = min(Rows, count - page * Rows);
    if (!click)
    {
        const char* names[Rows];
        for (int i = 0; i < visible; ++i) names[i] = list[page * Rows + i].name;
        FriendClient::Lookup(names, visible);
    }
    for (int i = 0; i < visible; ++i)
    {
        const auto& person = list[page * Rows + i];
        const Rectangle2D row(x + 26, y + 126 + i * 42, Width - 52, 39);
        const int top = row.iY + 7;
        const bool self = !_stricmp(person.name, UNITDATA->GetName());
        if (!click)
        {
            const int job = FriendClient::Job(person.name);
            Row(row, person.online);
            Person(row, job, person.name, job ? ClassName(job) : nullptr, self);
            if (tab == Friends)
            {
                MANAGEWINDOW->RefreshFriendStatus(person.slot);
                Status(x + 330, row.iY + 20, person.online);
            }
        }
        const Rectangle2D change(x + 598, top, 88, 26);
        if (self)
        {
            if (!click) Caption(change, "You", gold, DT_CENTER);
            continue;
        }
        if (Action(click, {x + 440, top, 78, 26}, "Whisper"))
        {
            Whisper(person.name);
            return;
        }
        if (canInvite && Action(click, {x + 524, top, 68, 26}, "Invite", !click && !Nearby(person.name) ? Faded : Plain))
            Invite(person.name);
        if (tab == Recent) Friendship(click, change, person.name);
        else if (Action(click, change, "Remove", Danger)) FriendClient::ConfirmRemoval(person.name);
    }

    auto* target = HUDHANDLER->GetTargetUnitData();
    if (!click) Rounded({x + 16, y + 434, Width - 32, 42}, cardColor);
    if (target && target->IsPlayer() && target->iID && target->iID != UNITDATA->iID)
    {
        if (!click)
        {
            Caption({x + 28, y + 434, 100, 42}, "Selected player");
            Label({x + 130, y + 434, 190, 42}, target->GetName(), gold);
        }
        Friendship(click, {x + 330, y + 442, 88, 26}, target->GetName());
    }
    else if (!click)
        Caption({x + 28, y + 434, 420, 42}, "Select a player in the world to add a friend.");
    Pager(x, y, pages, click);
}

// Asks again when a filter or page changes, and keeps an open list up to date.
void RefreshOnline()
{
    const int wanted = tab == Online ? max(0, page) : 0;
    const bool same = players.askedPage == wanted && players.askedJob == players.job && players.askedNear == players.nearLevel;
    const DWORD wait = !same ? 300 : !players.answered ? 1500 : tab == Online ? 5000 : 15000;
    if (players.askedAt && TICKCOUNT - players.askedAt < wait) return;
    OnlinePlayers::Request request;
    request.page = players.askedPage = wanted;
    request.job = players.askedJob = players.job;
    request.nearLevel = players.askedNear = players.nearLevel;
    players.askedAt = TICKCOUNT;
    players.answered = false;
    SENDPACKETG(reinterpret_cast<Packet*>(&request), TRUE);
}

void OnlineRoster(int x, int y, bool click)
{
    const auto& list = players.data;
    int pick = players.job;
    const char* hint = nullptr;
    if (!click) Rounded({x + 16, y + 92, Width - 32, 50}, cardColor);
    for (int job = 0; job < OnlinePlayers::Classes; ++job)
    {
        const Rectangle2D box(job ? x + 85 + (job - 1) * 61 : x + 26, y + 98, job ? 58 : 55, 38);
        const bool lit = Hover(box), chosen = players.job == job;
        if (click)
        {
            if (lit) pick = chosen ? 0 : job;
            continue;
        }
        Rounded(box, chosen ? 0xFF1F6A5C : lit ? 0xFF406075 : 0xFF223A4C);
        if (lit) hint = job ? ClassName(job) : "Every class";
        const int count = list.counts[job];
        const DWORD color = chosen ? mint : count ? pale : 0xFF6F8794;
        if (job)
        {
            Portrait(job, box.iX + 2, box.iY + 2);
            Caption({box.iX + 36, box.iY, 22, 38}, count > 99 ? "99" : FormatString("%d", count), color, DT_CENTER);
        }
        else
        {
            Caption({box.iX, box.iY + 20, 55, 14}, FormatString("%d", count), color, DT_CENTER);
            Label({box.iX, box.iY + 3, 55, 18}, "All", color, true);
        }
    }
    if (click && pick != players.job)
    {
        players.job = pick;
        page = 0;
        return;
    }

    if (!click)
    {
        const char* title = players.job ? ClassName(players.job) : "ALL CLASSES";
        Card({x + 16, y + 148, Width - 32, 278}, title);
        Caption({x + 270, y + 154, 280, 22}, hint ? FormatString("Show: %s", hint) : "Highest level first", hint ? gold : muted, DT_RIGHT);
    }
    const Rectangle2D nearBox(x + 564, y + 153, 122, 24);
    if (!click) Chip(nearBox, "Near my level", players.nearLevel);
    else if (Hover(nearBox))
    {
        players.nearLevel = !players.nearLevel;
        page = 0;
        return;
    }

    // A list for other filters is still on its way. Keep the old rows visible, but not clickable.
    const bool current = players.received && list.job == players.job && (list.nearLevel != 0) == players.nearLevel;
    const int pages = max(1, (list.total + OnlinePlayers::Rows - 1) / OnlinePlayers::Rows);
    if (current) page = max(0, min(page, pages - 1));
    if (!players.received)
    {
        if (!click) Label({x + 26, y + 270, Width - 52, 32}, "Loading players...", muted, true);
        return;
    }
    if (click && !current) return;
    if (!click && !list.total)
        Empty(x, y + 256, "No players found", players.job || players.nearLevel ? "Try another class or level filter." : "Nobody is visible online right now.");

    const auto& party = PARTYHANDLER->GetPartyData();
    const bool canInvite = !party.iMembersCount || (party.saMembers[0].sData.iID == UNITDATA->iID &&
        party.iMembersCount < MAX_PARTY_MEMBERS);
    for (int i = 0; i < OnlinePlayers::Rows && list.page * OnlinePlayers::Rows + i < list.total; ++i)
    {
        const auto& person = list.rows[i];
        const Rectangle2D row(x + 26, y + 180 + i * 41, Width - 52, 38);
        const int top = row.iY + 6;
        const bool self = !_stricmp(person.name, UNITDATA->GetName());
        auto* nearby = click || self ? nullptr : Nearby(person.name);
        if (!click)
        {
            Row(row, self);
            Person(row, person.job, person.name, ClassName(person.job), self);
            Label({x + 262, row.iY, 70, row.iHeight}, FormatString("Lv. %d", person.level), gold);
            if (nearby) Pill({x + 344, row.iY + 10, 60, 18}, "Nearby", 0xFF23566B, 0xFFCDEBFA);
        }
        const Rectangle2D last(x + 598, top, 88, 26);
        if (self)
        {
            if (!click) Caption(last, "You", gold, DT_CENTER);
            continue;
        }
        if (Action(click, {x + 440, top, 78, 26}, "Whisper"))
        {
            Whisper(person.name);
            return;
        }
        if (canInvite && Action(click, {x + 524, top, 68, 26}, "Invite", !click && !nearby ? Faded : Plain))
            Invite(person.name);
        Friendship(click, last, person.name);
    }

    if (!click)
    {
        Rounded({x + 16, y + 434, Width - 32, 42}, cardColor);
        Caption({x + 28, y + 434, 260, 42}, FormatString("%d %s online", list.online, list.online == 1 ? "player" : "players"));
        if (list.rank) Label({x + 300, y + 434, 280, 42}, FormatString("You are #%d of %d in this list", list.rank, list.total), gold);
    }
    Pager(x, y, pages, click);
}

void ClanRoster(int x, int y, bool click)
{
    using Op = NativeClans::Action;
    if (!click) ClanClient::Sync(true);
    if (!ClanClient::Loaded())
    {
        if (click) return;
        Rounded({x + 16, y + 92, Width - 32, 384}, cardColor);
        Label({x + 26, y + 260, Width - 52, 32}, "Loading clan membership...", muted, true);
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
            Rounded({x + 16, y + 92, Width - 32, 384}, cardColor);
            Empty(x, y + 200, "You are not in a clan", clanNpcToken ? "Creating a clan costs 500,000 gold."
                : "Accept an invitation, or visit a Clan Master to create one for 500,000 gold.");
            if (clanNpcToken) Caption({x + 26, y + 326, Width - 52, 24}, "Choose a name with 3 to 16 letters or numbers.", muted, DT_CENTER);
        }
        if (clanNpcToken && Action(click, {x + 270, y + 278, 180, 38}, "Create clan", Primary))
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
        Rounded({x + 16, y + 92, Width - 32, 56}, cardColor);
        Rounded({x + 26, y + 100, 40, 40}, trackColor);
        auto badge = ClanClient::Badge(clan.icon);
        if (badge) UI::ImageRender::Render(badge->sTexture.pcD3DTexture, x + 30, y + 104, 32, 32, 0, 0, -1, 1.0f);
        Label({x + 78, y + 98, 260, 24}, clan.name, gold, false, true);
        Caption({x + 78, y + 122, 260, 18}, FormatString("%d of %d members online", online, clan.count));
        Rounded({x + 16, y + 156, Width - 32, 270}, cardColor);
        Rounded({x + 16, y + 434, Width - 32, 42}, cardColor);
    }
    if (leader)
    {
        if (Action(click, {x + 454, y + 105, 112, 30}, "Invite player", Primary)) ClanClient::Ask(Op::Invite);
        if (Action(click, {x + 574, y + 105, 120, 30}, "Upload emblem")) ClanClient::ChooseEmblem();
    }
    else if (!click)
    {
        Caption({x + 494, y + 98, 200, 18}, "Clan leader", muted, DT_RIGHT);
        Caption({x + 454, y + 119, 240, 20}, clan.leader, gold, DT_RIGHT);
    }

    for (int i = 0; i < perPage && page*perPage+i < clan.count; ++i)
    {
        const auto& member = clan.members[page*perPage+i];
        const Rectangle2D row(x + 26, y + 161 + i * 44, Width - 52, 41);
        const int top = row.iY + 7;
        const bool self = !_stricmp(member.name, UNITDATA->GetName());
        if (!click)
        {
            Row(row, member.online != 0);
            const bool known = member.job >= 1 && member.job <= 10;
            Person(row, known ? member.job : 0, member.name,
                known ? FormatString("Lv. %d   %s", member.level, ClassName(member.job)) : FormatString("Lv. %d", member.level), self);
            if (!_stricmp(member.name, clan.leader))
                Pill({x + 262, row.iY + 11, 54, 19}, "Leader", gold, 0xFF1B2530);
            Status(x + 330, row.iY + 20, member.online != 0);
        }
        if (self)
        {
            if (!click) Caption({x + 598, top, 88, 26}, "You", gold, DT_CENTER);
            continue;
        }
        if (Action(click, {x + 406, top, 68, 26}, "Whisper")) { Whisper(member.name); return; }
        Friendship(click, {x + 480, top, 78, 26}, member.name);
        if (leader)
        {
            if (Action(click, {x + 564, top, 68, 26}, "Promote")) ClanClient::Confirm(Op::Transfer, &member);
            if (Action(click, {x + 638, top, 48, 26}, "Kick", Danger)) ClanClient::Confirm(Op::Kick, &member);
        }
        else if (member.online && Action(click, {x + 564, top, 122, 26}, "Invite to party",
            !click && !Nearby(member.name) ? Faded : Plain)) Invite(member.name);
    }

    const bool alone = leader && clan.count == 1;
    if (!leader)
    {
        if (Action(click, {x + 26, y + 442, 110, 26}, "Leave clan", Danger)) ClanClient::Confirm(Op::Leave);
    }
    else if (alone && clanNpcToken)
    {
        if (Action(click, {x + 26, y + 442, 110, 26}, "Disband", Danger)) ClanClient::Confirm(Op::Disband, nullptr, clanNpcToken);
    }
    else if (!click)
        Caption({x + 28, y + 434, 420, 42}, alone ? "Visit a Clan Master to disband." : "Emblems can be PNG, JPG or BMP, 32 x 32.");
    Pager(x, y, pages, click);
}

void ResourceBar(int x, int y, const char* name, const CurMax& value, DWORD color)
{
    Caption({x, y - 8, 24, 16}, name);
    Rounded({x + 26, y - 4, 134, 8}, trackColor);
    if (value.sMax > 0 && value.sCur > 0)
        Fill({x + 28, y - 2, min(130, 130 * value.sCur / value.sMax), 4}, color);
}

void PartyRoster(int x, int y, bool click)
{
    const auto& party = PARTYHANDLER->GetPartyData();
    if (party.iMembersCount < 1)
    {
        if (!click)
        {
            Rounded({x + 16, y + 92, Width - 32, 384}, cardColor);
            Empty(x, y + 200, "You are playing solo", "Invite a nearby player from Friends or look for a group.");
        }
        if (Action(click, {x + 270, y + 278, 180, 38}, "Open Party Finder", Primary)) AutoPlay::OpenFinder();
        return;
    }
    const bool leader = party.saMembers[0].sData.iID == UNITDATA->iID;
    if (!click)
    {
        Card({x + 16, y + 92, Width - 32, 334}, GetPartyMode(party.eMode),
            FormatString("%d of %d members", party.iMembersCount, MAX_PARTY_MEMBERS));
        Rounded({x + 16, y + 434, Width - 32, 42}, cardColor);
    }
    for (int i = 0; i < MAX_PARTY_MEMBERS; ++i)
    {
        const Rectangle2D row(x + 26, y + 126 + i * 49, Width - 52, 45);
        if (i >= party.iMembersCount)
        {
            if (click) break;
            Rounded(row, 0xFF122230);
            Caption(row, "Open slot", 0xFF7F96A4, DT_CENTER);
            continue;
        }
        const auto& member = party.saMembers[i];
        const auto& data = member.sData;
        const bool self = data.iID == UNITDATA->iID;
        const int top = row.iY + 9;
        if (!click)
        {
            Row(row, self);
            Person(row, member.cCharacterClass, member.szCharacterName,
                FormatString("Lv. %d   %s", data.sLevel, ClassName(member.cCharacterClass)), self);
            if (i == 0) Pill({x + 216, row.iY + 13, 54, 19}, "Leader", gold, 0xFF1B2530);
            ResourceBar(x + 284, row.iY + 14, "HP", data.sHP, 0xFFED8479);
            ResourceBar(x + 284, row.iY + 31, "MP", data.sMP, 0xFF77BBEF);
        }
        if (self)
        {
            if (!click) Caption({x + 598, top, 88, 27}, "You", gold, DT_CENTER);
            continue;
        }
        if (Action(click, {x + (leader ? 462 : 618), top, 68, 27}, "Whisper"))
        {
            Whisper(member.szCharacterName);
            return;
        }
        if (!leader) continue;
        if (Action(click, {x + 536, top, 92, 27}, "Make leader")) PARTYWINDOW->ConfirmAction(PARTYACTION_Delegate, i);
        if (Action(click, {x + 634, top, 52, 27}, "Kick", Danger)) PARTYWINDOW->ConfirmAction(PARTYACTION_Kick, i);
    }
    if (Action(click, {x + 26, y + 442, 110, 26}, "Party Finder", Primary)) AutoPlay::OpenFinder();
    if (leader)
    {
        if (Action(click, {x + 144, y + 442, 110, 26}, "Change mode")) PARTYWINDOW->ConfirmAction(PARTYACTION_ChangeMode);
        if (Action(click, {x + 466, y + 442, 110, 26}, "Disband", Danger)) PARTYWINDOW->ConfirmAction(PARTYACTION_DisbandParty);
    }
    if (Action(click, {x + 584, y + 442, 110, 26}, "Leave party", Danger)) PARTYWINDOW->ConfirmAction(PARTYACTION_Leave);
}

// Friends online, players online, party size and clan members online. Empty when there is nothing to count.
const char* TabCount(int i)
{
    int count = 0;
    if (i == Party)
    {
        count = PARTYHANDLER->GetPartyData().iMembersCount;
        return count > 0 ? FormatString("%d/%d", count, MAX_PARTY_MEMBERS) : "";
    }
    if (i == Online) count = players.received ? players.data.online : 0;
    else if (i == Friends)
    {
        for (int k = 0; k < MAX_FRIENDS; ++k)
            if (*MANAGEWINDOW->FriendName(k) && MANAGEWINDOW->baFriendStatus[k]) ++count;
    }
    else if (i == Clan && ClanClient::Loaded() && ClanClient::Members().clan)
    {
        const auto& clan = ClanClient::Members();
        for (int k = 0; k < clan.count; ++k) if (clan.members[k].online) ++count;
    }
    return count ? FormatString("%d", count) : "";
}

void Panel(bool click)
{
    const auto box = Box();
    const int x = box.iX, y = box.iY;
    if (!click)
    {
        RefreshOnline();
        Frame(box, 78);
        Label({x + 18, y + 7, 100, 30}, "SOCIAL", gold, false, true);
        Caption({x + Width - 202, y + 8, 152, 30}, "D or Esc to close", muted, DT_RIGHT);
        Chip(CloseButton(box), "X", false);
    }
    else if (Hover(CloseButton(box))) { Close(); return; }
    else if (Hover({x, y, Width, 44}))
    {
        dragging = true;
        dragX = MOUSEHANDLER->GetPosition()->iX - x;
        dragY = MOUSEHANDLER->GetPosition()->iY - y;
        return;
    }
    const char* titles[] = {"Friends", "Online", "Party", "Recent", "Clan"};
    const int width = (Width - 32) / _countof(titles);
    for (int i = 0; i < _countof(titles); ++i)
    {
        const Rectangle2D button(x + 16 + i * width, y + 46, width, 34);
        if (!click)
        {
            TabButton(button, titles[i], tab == i);
            const char* count = TabCount(i);
            if (*count) Pill({button.iX + width / 2 + 34, button.iY + 8, 30, 18}, count, 0xFF2A8F78, 0xFFEFFFF8);
        }
        else if (Hover(button))
        {
            tab = static_cast<Tab>(i);
            if (tab != Clan) clanNpcToken = 0;
            page = 0;
            return;
        }
    }
    if (tab == Online) OnlineRoster(x, y, click);
    else if (tab == Party) PartyRoster(x, y, click);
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

void Receive(const OnlinePlayers::Result& result)
{
    constexpr int Rows = OnlinePlayers::Rows, Classes = OnlinePlayers::Classes;
    if (result.job < 0 || result.job >= Classes || result.total < 0 || result.total > 100000 || result.page < 0 ||
        result.page > max(0, result.total - 1) / Rows) return;
    for (int i = 0; i < Rows && result.page * Rows + i < result.total; ++i)
    {
        const auto& row = result.rows[i];
        if (!row.name[0] || row.name[31] || row.job < 1 || row.job >= Classes) return;
    }
    // An answer to an older filter or page would undo the latest click.
    if (result.job != players.askedJob || (result.nearLevel != 0) != players.askedNear) return;
    players.data = result;
    players.received = players.answered = true;
    if (tab == Online && page == players.askedPage) page = players.askedPage = result.page;
}

void AddFriend(const char* name)
{
    if (!Available()) return;
    FriendClient::RequestFriend(name);
}

void Render()
{
    dragging = dragging && open && Available() && MouseDown();
    if (dragging)
    {
        panelX = max(0, MOUSEHANDLER->GetPosition()->iX - dragX);
        panelY = max(0, MOUSEHANDLER->GetPosition()->iY - dragY);
    }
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
