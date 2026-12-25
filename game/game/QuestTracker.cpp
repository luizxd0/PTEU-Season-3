#include "stdafx.h"
#include "QuestTracker.h"
#include "HudPanel.h"
#include "QuestNavigator.h"
#include "CQuestGame.h"
#include "CPartyWindow.h"
#include "../../shared/MorionPromotion.h"
#include "../../shared/RoyalAmulet.h"

namespace QuestTracker
{
namespace
{
using namespace HudPanel;
constexpr int Width = 314, Pad = 12, HeaderHeight = 30, ContentTop = HeaderHeight + 8, DefaultX = 14, DefaultY = 88;
constexpr DWORD titleColor = 0xFFFFC457, objectiveColor = 0xFFB9BEC2;
constexpr DWORD panelColor = 0x80101814, trackedColor = 0x50D08A30, hoverColor = 0x28FFFFFF;

struct Line
{
    int quest;
    int indent, height;
    bool title;
    DWORD color;
    std::string text;
};

std::vector<Line> lines;
int count = 0, scroll = 0, shown = 0;
DWORD built = 0;

// Saved per character in game.ini.
struct Settings
{
    int character = 0;
    int collapsed = 0, x = DefaultX, y = DefaultY;
    int tracked = 0; // Quest shown by the navigator, 0 = none

    void Profile(bool write)
    {
        INI::CReader ini("game.ini");
        const std::string section = FormatString("QuestTracker.%.31s", UNITDATA->GetName());
        const auto field = [&](const char* name, int& value)
        {
            if (write) ini.WriteInt(section.c_str(), name, value);
            else value = ini.ReadInt(section.c_str(), name, value);
        };
        field("Collapsed", collapsed);
        field("X", x);
        field("Y", y);
        field("Tracked", tracked);
    }
} config;

bool dragging = false, capture = false;
bool trackedSeen = false; // The list arrives after login, so a missing quest is not always over
int dragX = 0, dragY = 0;

bool Available()
{
    return Game::GetGameMode() == GAMEMODE_InGame && UNITDATA && UNITDATA->iID && UNITDATA->GetName()[0] &&
        !ISBIGMAP && CQUESTGAME && CQUESTGAME->GetQuestInstance() && !CQUESTGAME->GetWindow()->IsClassicNPCWindowOpen();
}

Rectangle2D Header() { return {config.x, config.y, Width, HeaderHeight}; }
Rectangle2D Toggle() { return {config.x + Pad, config.y + 7, 18, 18}; }

void AddLine(QuestData& quest, const char* text, DWORD color, int indent, bool title = false)
{
    const int font = title ? SerifFont(17) : TextFont();
    lines.push_back({quest.GetID(), indent, title ? 21 : 17, title, color, Shorten(font, text, Width - 2 * Pad - indent)});
}

void AddQuest(QuestData& quest)
{
    AddLine(quest, quest.GetName(), titleColor, 2, true);
    std::string description = quest.GetShortDescription();
    const auto* recipe = MorionPromotion::Delivery(quest.GetID());
    const bool made = recipe && ITEMHANDLER->GetItemAmountByCode(recipe->product);
    if (recipe && made) description = recipe->handIn;
    else if (RoyalAmulet::isQuest(quest.GetID()))
    {
        char text[256];
        RoyalAmulet::describe(text, sizeof(text), UNITDATA->sCharacterData.iLevel);
        RoyalAmulet::itemLabel(quest.GetItemName(0), UNITDATA->sCharacterData.iLevel);
        description = text;
    }
    // Rewards follow on later lines and stay in the Quest Book.
    description = description.substr(0, description.find_first_of("\r\n"));
    if (!description.empty()) AddLine(quest, description.c_str(), pale, 16);

    if (quest.IsFinished() && (!recipe || made))
        AddLine(quest, "Ready to hand in", mint, 26);
    else
    {
        const auto objective = [&](const char* name, int done, int needed)
        {
            AddLine(quest, FormatString("%s: %d/%d", name, done, needed), done >= needed ? mint : objectiveColor, 26);
        };
        for (int i = 0; i < QUEST_MONSTERITEM_MAX && quest.GetMonstersReq(i) > 0; ++i)
            objective(quest.GetMonsterName(i), quest.GetMonsterKilledAmount(i), quest.GetMonstersReq(i));
        if (recipe && !made)
            objective(recipe->ingredientName, ITEMHANDLER->GetItemAmountByCode(recipe->ingredient), recipe->amount);
        for (int i = 0; !recipe && i < QUEST_MONSTERITEM_MAX && quest.GetItemsReq(i) > 0; ++i)
            objective(quest.GetItemName(i), quest.GetItemsCollected(i), quest.GetItemsReq(i));
    }
    const auto clock = [&](const char* name, DWORD seconds)
    {
        AddLine(quest, FormatString("%s: %02u:%02u:%02u", name, seconds / 3600, seconds / 60 % 60, seconds % 60), objectiveColor, 26);
    };
    if (quest.IsTimeQuest())
    {
        clock("Time left", quest.GetTimeQuest());
        if (quest.GetWaitTime() > 0) clock("Wait time", quest.GetWaitTime());
    }
    lines.back().height += 5;
}

void Track(int quest)
{
    QuestNavigator::StopWalk();
    config.tracked = quest;
    trackedSeen = quest != 0;
    config.Profile(true);
}

// Quests of the current map come first.
std::vector<QuestData*> Ordered()
{
    std::vector<QuestData*> ordered;
    if (!CQUESTGAME || !CQUESTGAME->GetQuestInstance()) return ordered;
    for (const bool here : {true, false})
        for (auto* quest : CQUESTGAME->GetQuestInstance()->GetData())
            if (quest && (quest->GetMapID() == MAP_ID) == here) ordered.push_back(quest);
    return ordered;
}

// Measuring text is slow, so the list is only rebuilt a few times per second.
void Build()
{
    if (built && TICKCOUNT - built < 250) return;
    built = TICKCOUNT;
    lines.clear();
    count = 0;
    for (auto* quest : Ordered())
    {
        ++count;
        AddQuest(*quest);
    }
    if (!config.tracked) return;
    if (std::any_of(lines.begin(), lines.end(), [](const Line& line) { return line.quest == config.tracked; }))
        trackedSeen = true;
    // Handed in or cancelled. Auto pathing chooses the next quest by itself.
    else if (trackedSeen && !QuestNavigator::Pathing()) Track(0);
}

// Leaves room for the chat, and for the party window when it is below the list.
int Bottom()
{
    int bottom = max(config.y + 150, RESOLUTION_HEIGHT - 360);
    const auto party = PARTYWINDOW->GetWindowParty();
    if (PARTYHANDLER->GetPartyData().iMembersCount > 1 && party && party->IsOpen() &&
        party->GetX() < config.x + Width && party->GetX() + party->GetWidth() > config.x && party->GetY() > config.y + 90)
        bottom = min(bottom, party->GetY() - 6);
    return bottom;
}

void Shadowed(Rectangle2D r, const Line& line)
{
    if (line.title) { Serif(r, line.text.c_str(), line.color); return; }
    Label({r.iX + 1, r.iY + 1, r.iWidth, r.iHeight}, line.text.c_str(), 0xE0000000);
    Label(r, line.text.c_str(), line.color);
}

// Calls use(line, rectangle) for every visible line. Returns where the list ends.
template<class Use>
int Visible(Use use)
{
    int y = config.y + ContentTop;
    const int bottom = Bottom();
    shown = 0;
    for (int i = scroll; i < int(lines.size()); ++i)
    {
        // The last row is kept free for the "more" note.
        const bool last = i + 1 == int(lines.size());
        if (y + lines[i].height > bottom - (last ? 0 : 18)) break;
        use(lines[i], Rectangle2D(config.x + Pad + lines[i].indent, y, Width - 2 * Pad - lines[i].indent, lines[i].title ? 21 : 17));
        y += lines[i].height;
        ++shown;
    }
    return y;
}

// The full width of a line, without gaps between the lines of a quest.
Rectangle2D Row(const Line& line, const Rectangle2D& text) { return {config.x + 5, text.iY, Width - 10, line.height}; }

int LastScroll()
{
    // Lines that fit when the end of the list touches the bottom.
    int room = Bottom() - config.y - ContentTop, first = int(lines.size());
    while (first > 0 && room >= lines[first - 1].height) room -= lines[--first].height;
    return first;
}

int HoveredQuest()
{
    int quest = 0;
    if (!config.collapsed)
        Visible([&](const Line& line, const Rectangle2D& r) { if (Hover(Row(line, r))) quest = line.quest; });
    return quest;
}

bool Prepare()
{
    if (!Available()) { dragging = false; return false; }
    if (config.character != UNITDATA->iID)
    {
        config = Settings{};
        config.character = UNITDATA->iID;
        config.Profile(false);
        trackedSeen = false;
        scroll = 0;
        built = 0;
    }
    Build();
    config.x = max(0, min(config.x, RESOLUTION_WIDTH - Width));
    config.y = max(0, min(config.y, RESOLUTION_HEIGHT - 200));
    scroll = max(0, min(scroll, LastScroll()));
    return count > 0;
}
}

void Render()
{
    if (!Prepare()) return;
    if (dragging)
    {
        if (MouseDown())
        {
            config.x = MOUSEHANDLER->GetPosition()->iX - dragX;
            config.y = MOUSEHANDLER->GetPosition()->iY - dragY;
            config.x = max(0, min(config.x, RESOLUTION_WIDTH - Width));
            config.y = max(0, min(config.y, RESOLUTION_HEIGHT - 200));
        }
        else
        {
            dragging = false;
            config.Profile(true);
        }
    }
    if (config.tracked) QuestNavigator::Render(config.tracked);

    int end = config.y + HeaderHeight;
    if (!config.collapsed)
    {
        end = Visible([](const Line&, const Rectangle2D&) {}) + 5;
        if (scroll + shown < int(lines.size())) end = Bottom() + 4;
    }
    RoundedPanel({config.x, config.y, Width, end - config.y}, panelColor);
    // Minimize / maximize button and heading.
    const auto button = Toggle();
    Rounded(button, 0xFFAD8A52);
    Rounded({button.iX + 1, button.iY + 1, 16, 16}, Hover(button) ? 0xFF40627A : 0xE0152736);
    Fill({button.iX + 5, button.iY + 8, 8, 2}, gold);
    if (config.collapsed) Fill({button.iX + 8, button.iY + 5, 2, 8}, gold);
    Serif({config.x + Pad + 25, config.y + 2, Width - 2 * Pad - 25, HeaderHeight - 2}, FormatString("Active Quests (%d)", count), gold);
    if (config.collapsed) return;
    Fill({config.x + Pad, config.y + HeaderHeight + 1, Width - 2 * Pad, 1}, 0xFF7A4A24);
    Fill({config.x + Pad, config.y + HeaderHeight + 2, Width - 2 * Pad, 1}, 0x80301808);

    const int hovered = MESSAGEBOX->IsOpen() ? 0 : HoveredQuest();
    Rectangle2D over;
    Visible([&](const Line& line, const Rectangle2D& r)
    {
        const auto row = Row(line, r);
        const bool tracked = line.quest == config.tracked;
        if (tracked)
        {
            Fill(row, trackedColor);
            Fill({config.x + 5, row.iY, 3, row.iHeight}, 0xFFFF9A2E);
        }
        else if (line.quest == hovered) Fill(row, hoverColor);
        if (line.quest == hovered && Hover(row)) over = row;
        Line drawn = line;
        if (line.title && line.quest == hovered) drawn.color = 0xFFFFFFFF;
        Shadowed(r, drawn);
    });
    if (scroll + shown < int(lines.size()))
    {
        int rest = 0;
        for (int i = scroll + shown; i < int(lines.size()); ++i) rest += lines[i].title;
        const std::string more = rest ? FormatString("%d more, use the mouse wheel", rest) : "Use the mouse wheel for more";
        const int y = Bottom() - 18;
        Caption({config.x + Pad + 3, y + 1, Width - 2 * Pad, 18}, more.c_str(), 0xE0000000);
        Caption({config.x + Pad + 2, y, Width - 2 * Pad, 18}, more.c_str(), gold);
    }
    if (hovered)
    {
        const bool right = config.x + Width + 262 <= RESOLUTION_WIDTH;
        const Rectangle2D hint(right ? config.x + Width + 6 : config.x - 262, over.iY, 256, 22);
        Rounded(hint, 0xF0101E2B);
        Caption(hint, hovered == config.tracked ? "Left click: stop navigation    Right click: cancel" :
            "Left click: navigate    Right click: cancel", gold, DT_CENTER);
    }
}

int NextHunt(const std::set<int>& except)
{
    const auto& party = PARTYHANDLER->GetPartyData();
    for (auto* quest : Ordered())
    {
        if (except.count(quest->GetID()) || QuestNavigator::Ready(*quest) ||
            (quest->IsTimeQuest() && !quest->GetTimeQuest())) continue;
        if (party.iRaidCount > 0 ? quest->QuestAllowsRaid() :
            party.iMembersCount > 0 ? quest->QuestAllowsParty() : quest->QuestAllowsSolo()) return quest->GetID();
    }
    return 0;
}

int ReadyQuest(int first)
{
    int ready = 0;
    for (auto* quest : Ordered())
        if (QuestNavigator::Ready(*quest))
        {
            if (quest->GetID() == first) return first;
            if (!ready) ready = quest->GetID();
        }
    return ready;
}

void Show(int quest)
{
    config.tracked = quest;
    trackedSeen = true;
    config.Profile(true);
}

bool OnMouseClick(CMouse* mouse)
{
    const auto event = mouse->GetEvent();
    if (capture && (event == EMouseEvent::ClickUpL || event == EMouseEvent::ClickUpR)) { capture = false; return true; }
    if ((event != EMouseEvent::ClickDownL && event != EMouseEvent::ClickDownR) || !Prepare() ||
        MESSAGEBOX->IsOpen() || INPUTBOX->IsOpen()) return false;
    const bool left = event == EMouseEvent::ClickDownL;
    if (left && config.tracked && QuestNavigator::OnMouseClick()) return capture = true;
    if (left && Hover(Toggle()))
    {
        config.collapsed = !config.collapsed;
        config.Profile(true);
        return capture = true;
    }
    // The heading moves the panel.
    if (left && Hover({config.x + Pad + 20, config.y, Width - 2 * Pad - 20, HeaderHeight}))
    {
        dragging = true;
        dragX = MOUSEHANDLER->GetPosition()->iX - config.x;
        dragY = MOUSEHANDLER->GetPosition()->iY - config.y;
        return capture = true;
    }
    const int id = HoveredQuest();
    if (!id) return false;
    if (left) Track(id == config.tracked ? 0 : id);
    else if (auto* quest = CQUESTGAME->GetQuestInstance()->GetQuest(id))
    {
        MESSAGEBOX->SetBoxType(CMessageBox::BOXTYPEID_YesNo);
        MESSAGEBOX->SetTitle("Are you sure?");
        MESSAGEBOX->SetDescription(FormatString("Do you want to cancel %s?", quest->GetName()));
        MESSAGEBOX->SetEvent([id](const UIEventArgs&) { CQUESTGAME->HandleCancelQuest(0, id); });
        MESSAGEBOX->Show();
    }
    return capture = true;
}

bool OnMouseScroll(CMouse* mouse)
{
    if (!Prepare() || config.collapsed || LastScroll() == 0) return false;
    if (!Hover({config.x, config.y, Width, Bottom() - config.y})) return false;
    scroll = max(0, min(scroll - mouse->GetDistance() * 3, LastScroll()));
    return true;
}
}
