#include "stdafx.h"
#include "HudPanel.h"
#include "AutoPlay.h"
#include "Dex.h"
#include "Market.h"
#include "SkillBar.h"
#include <cmath>
#include <map>
#include <vector>

namespace SkillBar
{
namespace
{
using namespace HudPanel;

const int Columns = 9, Slots = 2 * Columns;
const int NativeSlots = 8;                  // F1 to F8 are the shortcuts of the game itself
const int SkillCount = 21;                  // The basic attack and 20 skills
const int GaugeFull = 35;                   // Skill::GageLength of a skill that is ready
const int Size = 38, Pitch = 40, Grip = 12;
const DWORD Shade = 0x50000000;             // Behind the slots. The ground stays visible.
const int Width = Grip + Columns * Pitch - 2, Height = 2 * Pitch - 2;

const int keys[Slots] = { VK_F1, VK_F2, VK_F3, VK_F4, VK_F5, VK_F6, VK_F7, VK_F8, VK_F9,
    '4', '5', '6', '7', '8', '9', '0', VK_OEM_MINUS, VK_OEM_PLUS };
const char* const labels[Slots] = { "F1", "F2", "F3", "F4", "F5", "F6", "F7", "F8", "F9",
    "4", "5", "6", "7", "8", "9", "0", "-", "=" };

// The numbers of Skill::MousePosi
enum Side { LeftSide = 1, RightSide = 2 };

struct Slot
{
    enum Kind { Empty, SkillSlot, ItemSlot } kind = Empty;
    unsigned id = 0;
    int side = RightSide;
};

// Skills on F1 to F8 are not in here but in Skill::ShortKey, which the server saves with the character.
Slot saved[Slots];
int profile = 0;
// Where the player put the bar, and the size of the screen at that time. Without one it has its default place.
int barX = 0, barY = 0, screenWidth = 0, screenHeight = 0;
bool down[Slots] = {};
DWORD usedItem = 0;

struct Drag
{
    enum Kind { None, Bar, FromSlot, FromSkills } kind = None;
    Slot content;
    int from = -1, startX = 0, startY = 0;
    int barX = 0, barY = 0;
    bool moved = false;
    DWORD released = 0;
} drag;

struct Cooldown
{
    int gauge = -1;
    DWORD seen = 0, started = 0, stepped = 0;
    DWORD cast = 0, ready = 0;              // When the flash of each began
    float left = 0, seconds = 0;            // Share and time that remain
    bool Running() const { return left > 0; }
} cooldowns[SkillCount];

std::map<unsigned, UI::Image*> icons;

bool Visible()
{
    return SETTINGSHANDLER->GetModel()->GetSettings().bShowSkillBar && Game::GetGameMode() == GAMEMODE_InGame && !ISBIGMAP &&
        UNITDATA && UNITDATA->iID && UNITDATA->iLoadedMapIndex >= 0 && UNITDATA->iLoadedMapIndex < 2 && FIELDGAME[UNITDATA->iLoadedMapIndex];
}

bool Locked() { return SETTINGSHANDLER->GetModel()->GetSettings().bLockUI != FALSE; }

// --- Skills -------------------------------------------------------------------

bool Usable(const Skill& skill)
{
    return skill.iFlag && skill.iID && skill.sSkillInfo.eSkillType != SKILLTYPE_Passive &&
        (skill.iLevel > 0 || skill.iID == SKILLID_DefaultAttack);
}

int FindSkill(unsigned id)
{
    for (int i = 0; i < SkillCount; ++i)
        if (SKILLSCHARACTER[i].iID == id && Usable(SKILLSCHARACTER[i])) return i;
    return -1;
}

int SideFor(const Skill& skill, bool left)
{
    if (skill.sSkillInfo.eSkillType == SKILLTYPE_Left) return LeftSide;
    if (skill.sSkillInfo.eSkillType == SKILLTYPE_Right) return RightSide;
    return left ? LeftSide : RightSide;
}

// The skill under the cursor in the skill window. The index keeps its last value while the window is closed.
Slot HoveredSkill(bool left)
{
    Slot slot;
    const int button = SKILL_INDEXBUTTON;
    if (!WINDOW_ISOPEN_SKILLS || WINDOW_ISOPEN_SKILLMASTER || button < 1 || button > SkillCount) return slot;
    const Skill& skill = SKILLSCHARACTER[button - 1];
    if (!Usable(skill)) return slot;
    slot.kind = Slot::SkillSlot;
    slot.id = skill.iID;
    slot.side = SideFor(skill, left);
    return slot;
}

// The engine fills the gauge one step every Mastery / 2 frames. A buff can shorten the steps,
// so the time is measured once a few of them have passed.
void UpdateCooldown(Cooldown& state, const Skill& skill, DWORD now)
{
    const int gauge = max(0, min(skill.GageLength, GaugeFull));
    if (state.gauge < 0 || now - state.seen > 1000)
    {
        state = Cooldown();
        state.gauge = gauge;
        state.stepped = now;
    }
    state.seen = now;
    if (gauge < state.gauge)
    {
        state.started = state.stepped = state.cast = now;
        state.ready = 0;
    }
    else if (gauge > state.gauge)
    {
        state.stepped = now;
        if (gauge == GaugeFull) state.ready = now;
    }
    state.gauge = gauge;
    if (gauge == GaugeFull) { state.left = state.seconds = 0; return; }

    float step = max(1, skill.Mastery / 2) * 1000.0f / 60;
    if (state.started && gauge >= 3) step = float(state.stepped - state.started) / gauge;
    const float part = step > 0 ? min(1.0f, (now - state.stepped) / step) : 1.0f;
    state.left = max(0.001f, (GaugeFull - gauge - part) / GaugeFull);
    state.seconds = state.left * GaugeFull * step / 1000;
}

// --- Items --------------------------------------------------------------------

bool IsPotion(unsigned id)
{
    const unsigned type = id & 0xFFFF0000;
    return type == ITEMTYPE_HealthPotion || type == ITEMTYPE_ManaPotion || type == ITEMTYPE_StaminaPotion;
}

bool FitsBar(ItemData* item)
{
    if (!item || !item->bValid) return false;
    const unsigned type = unsigned(item->sItem.sItemID.ToItemType());
    return type == ITEMTYPE_ForceOrb || type == 0x03120000 /* Magic forces */ || type == ITEMTYPE_EtherCore ||
        type == ITEMTYPE_MonsterCrystal || IsPotion(unsigned(item->sItem.sItemID.ToInt())) ||
        item->sItem.sItemID.ToItemID() == ITEMID_TeleportCore;
}

Slot ItemOf(ItemData* item)
{
    Slot slot;
    if (!FitsBar(item)) return slot;
    slot.kind = Slot::ItemSlot;
    slot.id = unsigned(item->sItem.sItemID.ToInt());
    return slot;
}

// Finds the first one in the bag. Potions in the belt come last, as they have keys of their own.
int CountItem(ItemData* page, unsigned id, int* first = nullptr)
{
    int count = 0, found = -1;
    for (int i = 0; i < INVENTORY_DATACOUNT; ++i)
    {
        if (!page[i].bValid || unsigned(page[i].sItem.sItemID.ToInt()) != id) continue;
        const int amount = IsPotion(id) ? page[i].sItem.iPotionCount : 1;
        if (amount <= 0) continue;
        count += amount;
        if (found < 0 || (page[found].iItemSlot && !page[i].iItemSlot)) found = i;
    }
    if (first && found >= 0) *first = found;
    return count;
}

const char* ItemName(unsigned id)
{
    const auto* item = ITEMHANDLER->FindItemTableByCode(id);
    return item ? item->szBaseName : "Item";
}

bool ActiveForce(unsigned id)
{
    return (id & 0xFFFF0000) == ITEMTYPE_ForceOrb && UNITDATA->eForceOrbItemID != ITEMID_None && CHARACTERGAME->dwForceOrbTotalDuration &&
        (unsigned(UNITDATA->eForceOrbItemID) & 0xFFFF) == (id & 0xFFFF);
}

// The time left is only sent now and then. The end of the force runs with the clock.
float ForceSeconds() { return max(0, int(UNITDATA->dwForceOrbTimeOut - TICKCOUNT)) / 1000.0f; }

// The engine's own right click in the bag, with the level checks, messages and packets that belong to it.
// It takes the item from the index under the cursor. The position only matters for potions.
void RightClickItem(int index)
{
    typedef void(__thiscall* Handler)(DWORD inventory, int x, int y);
    int& hovered = *reinterpret_cast<int*>(0x035EB65C);
    const int before = hovered;
    hovered = index + 1;
    reinterpret_cast<Handler>(0x004C3930)(0x035EBB20, -1, -1);
    hovered = before;
}

void UseItem(unsigned id)
{
    if (CHARACTERGAME->GetCurrentHP() <= 0 || (usedItem && TICKCOUNT - usedItem < 500)) return;
    usedItem = TICKCOUNT;
    if (AutoPlay::BagBusy() || Market::IsOpen())
    {
        TITLEBOX(ITEMHANDLER->GetMouseItem()->bValid ? "Put down the item first" : "Close the open window first");
        return;
    }
    int index = -1;
    if (IsPotion(id))
    {
        auto* page = CountItem(INVENTORYITEMS, id, &index) ? INVENTORYITEMS : TEMPINVENTORYITEMS;
        if (index >= 0 || CountItem(page, id, &index)) AutoPlay::DrinkPotion(&page[index]);
        else TITLEBOX("You have no %s", ItemName(id));
        return;
    }
    if (!CountItem(INVENTORYITEMS, id, &index))
    {
        if (CountItem(TEMPINVENTORYITEMS, id)) TITLEBOX("%s is in your other bag", ItemName(id));
        else TITLEBOX("You have no %s", ItemName(id));
        return;
    }
    if (!Market::OnItemClick(&INVENTORYITEMS[index])) RightClickItem(index);
}

// --- Slots --------------------------------------------------------------------

Slot Get(int i)
{
    if (i < NativeSlots)
        for (int k = 0; k < SkillCount; ++k)
        {
            const Skill& skill = SKILLSCHARACTER[k];
            if (skill.ShortKey != i + 1 || !Usable(skill)) continue;
            Slot slot;
            slot.kind = Slot::SkillSlot;
            slot.id = skill.iID;
            slot.side = skill.MousePosi == LeftSide ? LeftSide : RightSide;
            return slot;
        }
    // A skill that is not learned any more leaves its slot empty.
    return saved[i].kind == Slot::SkillSlot && FindSkill(saved[i].id) < 0 ? Slot() : saved[i];
}

void Save()
{
    INI::CReader ini("game.ini");
    const std::string section = FormatString("SkillBar.%.31s", UNITDATA->GetName());
    ini.WriteInt(section.c_str(), "X", barX);
    ini.WriteInt(section.c_str(), "Y", barY);
    ini.WriteInt(section.c_str(), "ScreenWidth", screenWidth);
    ini.WriteInt(section.c_str(), "ScreenHeight", screenHeight);
    for (int i = 0; i < Slots; ++i)
    {
        // FormatString has a single buffer.
        const std::string key = FormatString("Slot%d", i + 1);
        ini.WriteString(section.c_str(), key.c_str(), FormatString("%d,%u,%d", int(saved[i].kind), saved[i].id, saved[i].side));
    }
}

void Load()
{
    INI::CReader ini("game.ini");
    const std::string section = FormatString("SkillBar.%.31s", UNITDATA->GetName());
    barX = ini.ReadInt(section.c_str(), "X", 0);
    barY = ini.ReadInt(section.c_str(), "Y", 0);
    screenWidth = ini.ReadInt(section.c_str(), "ScreenWidth", 0);
    screenHeight = ini.ReadInt(section.c_str(), "ScreenHeight", 0);
    for (int i = 0; i < Slots; ++i)
    {
        saved[i] = Slot();
        int kind = 0, side = 0;
        unsigned id = 0;
        const std::string text = ini.ReadString(section.c_str(), FormatString("Slot%d", i + 1));
        if (sscanf_s(text.c_str(), "%d,%u,%d", &kind, &id, &side) != 3 || !id) continue;
        if (kind != Slot::ItemSlot && (kind != Slot::SkillSlot || i < NativeSlots)) continue;
        saved[i].kind = Slot::Kind(kind);
        saved[i].id = id;
        saved[i].side = side == LeftSide ? LeftSide : RightSide;
    }
}

void Assign(int i, const Slot& slot)
{
    saved[i] = slot;
    if (i < NativeSlots)
    {
        for (int k = 0; k < SkillCount; ++k)
            if (SKILLSCHARACTER[k].ShortKey == i + 1) SKILLSCHARACTER[k].ShortKey = 0;
        if (slot.kind == Slot::SkillSlot)
        {
            saved[i] = Slot();
            const int index = FindSkill(slot.id);
            if (index >= 0)
            {
                SKILLSCHARACTER[index].ShortKey = i + 1;
                SKILLSCHARACTER[index].MousePosi = slot.side;
            }
        }
    }
    Save();
}

void Swap(int from, int to)
{
    if (from == to) return;
    const Slot moving = Get(from), other = Get(to);
    Assign(from, Slot());
    Assign(to, moving);
    if (other.kind) Assign(from, other);
}

void Select(const Slot& slot, int side)
{
    const int index = FindSkill(slot.id);
    if (index < 0) return;
    Skill* skill = &SKILLSCHARACTER[index];
    if (SideFor(*skill, side == LeftSide) == LeftSide) USESKILLS.pLeftSkill = skill;
    else USESKILLS.pRightSkill = skill;
}

// --- Layout -------------------------------------------------------------------

// The HUD has the same size at every resolution and starts at the lower left corner of the screen.
const int HudWidth = 800, PanelHeight = 212;

// The place the player chose, on a screen of the current size.
void Wanted(int& x, int& y)
{
    x = 587;                                // To the right of the gauges, above the menu buttons
    y = RESOLUTION_HEIGHT - 70 - Height;
    if (screenWidth > 0 && screenHeight > 0)
    {
        // Near the HUD the bar stays with it, and elsewhere with the closest edges of the screen.
        const int right = screenWidth - barX - Width, bottom = screenHeight - barY - Height;
        const bool hud = barX < HudWidth && bottom < PanelHeight;
        x = hud || barX <= right ? barX : RESOLUTION_WIDTH - right - Width;
        y = hud || bottom < barY ? RESOLUTION_HEIGHT - bottom - Height : barY;
    }
    KeepVisible(x, y, Width, Height);
}

// Everything the bar must not cover.
std::vector<Rectangle2D> Occupied()
{
    const int bottom = RESOLUTION_HEIGHT;
    std::vector<Rectangle2D> areas = {
        {288, bottom - 67, max(HudWidth, RESOLUTION_WIDTH) - 288, 67},  // Menu buttons with their labels
        {300, bottom - 106, 194, 106} };                                // Gauges
    if (READDWORD(0x035E10D0)) areas.push_back({690, bottom - 130, 136, 130}); // System menu
    if (WINDOW_ISOPEN_INVENTORY || WINDOW_ISOPEN_SKILLS || WINDOW_ISOPEN_CHARACTERINFO)
        areas.push_back({0, bottom - PanelHeight, HudWidth, PanelHeight});
    if (WINDOW_ISOPEN_NPC_SHOP || WINDOW_ISOPEN_PERSONALSHOP_ME || WINDOW_ISOPEN_PERSONALSHOP_OTHERS || WINDOW_ISOPEN_TRADE ||
        WINDOW_ISOPEN_WAREHOUSE || WINDOW_ISOPEN_MIXING || WINDOW_ISOPEN_CRAFTING || WINDOW_ISOPEN_AGING ||
        WINDOW_ISOPEN_SMELTING || WINDOW_ISOPEN_RESETMIX)
        areas.push_back({0, 40, 350, 360});
    if (ISSHOW_MINIMAP)
    {
        const auto map = MINIMAPHANDLER->GetMiniMapBox();               // Without its frame and title
        areas.push_back({map.iX - 9, map.iY - 24, map.iWidth + 16, map.iHeight + 30});
    }
    const auto chat = CHATBOX->GetWindow();
    if (chat && chat->IsOpen()) areas.push_back({chat->GetX(), chat->GetY(), int(chat->GetWidth()), int(chat->GetHeight())});
    return areas;
}

// The free place closest to the one the player chose.
Rectangle2D Box()
{
    int wantedX, wantedY;
    Wanted(wantedX, wantedY);
    const Rectangle2D wanted(wantedX, wantedY, Width, Height);
    if (drag.kind == Drag::Bar && drag.moved) return wanted;

    const int gap = 2;
    const auto areas = Occupied();
    std::vector<int> columns = { wantedX }, rows = { wantedY };
    for (const auto& area : areas)
    {
        columns.push_back(area.iX - Width - gap);
        columns.push_back(area.iX + area.iWidth + gap);
        rows.push_back(area.iY - Height - gap);
        rows.push_back(area.iY + area.iHeight + gap);
    }
    Rectangle2D best = wanted;
    int distance = INT_MAX;
    for (int x : columns)
        for (int y : rows)
        {
            const int away = (x - wantedX) * (x - wantedX) + (y - wantedY) * (y - wantedY);
            if (away >= distance || x < 0 || y < 0 || x + Width > RESOLUTION_WIDTH || y + Height > RESOLUTION_HEIGHT) continue;
            bool free = true;
            for (const auto& area : areas)
                free = free && (x >= area.iX + area.iWidth || x + Width <= area.iX || y >= area.iY + area.iHeight || y + Height <= area.iY);
            if (!free) continue;
            best = Rectangle2D(x, y, Width, Height);
            distance = away;
        }
    return best;
}

Rectangle2D SlotBox(Rectangle2D box, int i)
{
    return {box.iX + Grip + i % Columns * Pitch, box.iY + i / Columns * Pitch, Size, Size};
}

int SlotAt(Rectangle2D box)
{
    for (int i = 0; i < Slots; ++i) if (Hover(SlotBox(box, i))) return i;
    return -1;
}

int SlotOf(int key)
{
    for (int i = 0; i < Slots; ++i) if (keys[i] == key) return i;
    return -1;
}

// A mouse button is held on a skill. The game then assigns F1 to F8 itself.
bool HoldingSkill() { return READDWORD(0x0367DF98) || READDWORD(0x0367DF9C); }

bool Typing() { return CHATBOX->IsInputFieldActive() || INPUTBOX->IsOpen() || MESSAGEBOX->IsOpen(); }

// What a key press would put into its slot.
Slot Pointed()
{
    const Slot skill = HoveredSkill(READDWORD(0x0367DF98) != 0); // The left button is held on it
    if (skill.kind || !WINDOW_ISOPEN_INVENTORY || Hover(Box())) return skill;
    return ItemOf(ITEMHANDLER->GetMouseItemHover());
}

bool PlaceCursorItem(int slot)
{
    auto* item = ITEMHANDLER->GetMouseItem();
    if (!item || !item->bValid) return false;
    if (slot < 0) return true;
    const Slot content = ItemOf(item);
    if (content.kind) Assign(slot, content);
    else TITLEBOX("Only skills, forces, cores, potions and crystals fit on the skill bar");
    // Back into the bag, unless the item may belong to another window.
    if (!WINDOW_ISOPEN_TRADE && !WINDOW_ISOPEN_WAREHOUSE && !WINDOW_ISOPEN_PERSONALSHOP_ME && !WINDOW_ISOPEN_MIXING &&
        !WINDOW_ISOPEN_CRAFTING && !WINDOW_ISOPEN_AGING && !WINDOW_ISOPEN_SMELTING)
        ITEMHANDLER->ResetItemMouse();
    return true;
}

// --- Drawing ------------------------------------------------------------------

UI::Image* SkillIcon(const Skill& skill)
{
    const auto known = icons.find(skill.iID);
    if (known != icons.end()) return known->second;
    const auto flag = UNITDATA->sCharacterData.iFlag;
    const char* folder = flag == CLASSFLAG_Mechanician ? "Mecha" : GetCharacterClassStringByFlag(flag);
    return icons[skill.iID] = skill.iID == SKILLID_DefaultAttack
        ? UI::ImageLoader::LoadImage("image\\Sinimage\\skill\\Skill_Normal.bmp")
        : UI::ImageLoader::LoadImage("image\\Sinimage\\skill\\%s\\Button\\%s.bmp", folder, skill.szFileName);
}

// The buttons are hexagons on black. Their middle fills a square slot.
void DrawSkill(Rectangle2D r, const Skill& skill, DWORD tint)
{
    auto* icon = SkillIcon(skill);
    if (icon && icon->GetTexture())
        UI::ImageRender::Render(icon->GetTexture(), r.iX + 1, r.iY + 1, 30, 30, 10, 8, tint, (r.iWidth - 2) / 30.0f);
}

void DrawContent(Rectangle2D r, const Slot& slot, DWORD tint = 0xFFFFFFFF)
{
    if (slot.kind == Slot::SkillSlot)
    {
        const int index = FindSkill(slot.id);
        if (index >= 0) DrawSkill(r, SKILLSCHARACTER[index], tint);
    }
    else if (slot.kind == Slot::ItemSlot)
        Dex::DrawItem({r.iX + 1, r.iY + 1, r.iWidth - 2, r.iHeight - 2}, slot.id);
}

void DrawBorder(Rectangle2D r, DWORD color)
{
    Fill({r.iX, r.iY, r.iWidth, 1}, color);
    Fill({r.iX, r.iY + r.iHeight - 1, r.iWidth, 1}, color);
    Fill({r.iX, r.iY + 1, 1, r.iHeight - 2}, color);
    Fill({r.iX + r.iWidth - 1, r.iY + 1, 1, r.iHeight - 2}, color);
}

// Darkens the share that remains. The edge runs clockwise from the top like the hand of a clock.
void DrawSweep(Rectangle2D r, float left, DWORD color)
{
    if (left <= 0) return;
    const float turn = 6.2831853f, start = (1 - min(1.0f, left)) * turn;
    const float cx = r.iX + r.iWidth / 2.0f, cy = r.iY + r.iHeight / 2.0f;
    EXEDrawVertex fan[7];
    int count = 0;
    const auto add = [&](float x, float y) { fan[count++] = { x, y, 0, 1, color, 0, 0, 0 }; };
    const auto edge = [&](float angle)
    {
        const float dx = sinf(angle), dy = -cosf(angle), reach = 1 / max(fabsf(dx), fabsf(dy));
        add(cx + dx * reach * r.iWidth / 2, cy + dy * reach * r.iHeight / 2);
    };
    add(cx, cy);
    edge(start);
    for (int corner = 1; corner < 8; corner += 2)
        if (corner * turn / 8 > start) edge(corner * turn / 8);
    edge(turn);

    auto* device = GRAPHICENGINE->GetDevice();
    const D3DRENDERSTATETYPE states[] = { D3DRS_CULLMODE, D3DRS_ZENABLE, D3DRS_LIGHTING, D3DRS_ALPHABLENDENABLE, D3DRS_SRCBLEND,
        D3DRS_DESTBLEND, D3DRS_ALPHATESTENABLE, D3DRS_FOGENABLE };
    const DWORD wanted[] = { D3DCULL_NONE, FALSE, FALSE, TRUE, D3DBLEND_SRCALPHA, D3DBLEND_INVSRCALPHA, FALSE, FALSE };
    const D3DTEXTURESTAGESTATETYPE stages[] = { D3DTSS_COLOROP, D3DTSS_COLORARG1, D3DTSS_ALPHAOP, D3DTSS_ALPHAARG1 };
    const DWORD diffuse[] = { D3DTOP_SELECTARG1, D3DTA_DIFFUSE, D3DTOP_SELECTARG1, D3DTA_DIFFUSE };
    DWORD oldStates[_countof(states)], oldStages[_countof(stages)], oldFormat = 0, oldNext = 0;
    IDirect3DBaseTexture9* oldTexture = nullptr;
    for (int i = 0; i < _countof(states); ++i)
    {
        device->GetRenderState(states[i], &oldStates[i]);
        device->SetRenderState(states[i], wanted[i]);
    }
    for (int i = 0; i < _countof(stages); ++i)
    {
        device->GetTextureStageState(0, stages[i], &oldStages[i]);
        device->SetTextureStageState(0, stages[i], diffuse[i]);
    }
    device->GetTextureStageState(1, D3DTSS_COLOROP, &oldNext);
    device->SetTextureStageState(1, D3DTSS_COLOROP, D3DTOP_DISABLE);
    device->GetTexture(0, &oldTexture);
    device->GetFVF(&oldFormat);

    device->SetTexture(0, nullptr);
    device->SetFVF(D3DFVF_XYZRHW | D3DFVF_DIFFUSE | D3DFVF_SPECULAR);
    device->DrawPrimitiveUP(D3DPT_TRIANGLEFAN, count - 2, fan, sizeof(EXEDrawVertex));

    if (oldFormat) device->SetFVF(oldFormat);
    device->SetTexture(0, oldTexture);
    if (oldTexture) oldTexture->Release();
    device->SetTextureStageState(1, D3DTSS_COLOROP, oldNext);
    for (int i = 0; i < _countof(stages); ++i) device->SetTextureStageState(0, stages[i], oldStages[i]);
    for (int i = 0; i < _countof(states); ++i) device->SetRenderState(states[i], oldStates[i]);
}

void DrawFlash(Rectangle2D r, DWORD& began, int duration, int strength, DWORD color, DWORD now)
{
    if (!began) return;
    const int age = int(now - began);
    if (age >= duration) { began = 0; return; }
    Fill({r.iX + 1, r.iY + 1, r.iWidth - 2, r.iHeight - 2}, DWORD(strength * (duration - age) / duration) << 24 | color);
}

std::string TimeText(float seconds)
{
    if (seconds >= 60) return std::string(FormatString("%dm", int(ceilf(seconds / 60))));
    return std::string(seconds < 3 ? FormatString("%.1f", seconds) : FormatString("%d", int(ceilf(seconds))));
}

void DrawSlot(Rectangle2D r, int i, DWORD now)
{
    static const int keyFont = FONTHANDLER->CreateFont("Arial", 13, 0, FALSE, TRUE, -1);
    static const int timeFont = FONTHANDLER->CreateFont("Arial", 20, 0, FALSE, TRUE, -1);
    const Slot slot = Get(i);
    const bool dragged = drag.kind == Drag::FromSlot && drag.moved && drag.from == i;
    DWORD border = Hover(r) ? 0xFFB9A98A : 0xB06E6553;
    Fill(r, Shade);

    if (slot.kind == Slot::SkillSlot && !dragged)
    {
        const int index = FindSkill(slot.id);
        const Skill& skill = SKILLSCHARACTER[index];
        auto& cooldown = cooldowns[index];
        // A full gauge without the flag means the equipped weapon does not fit.
        const bool blocked = !cooldown.Running() && !skill.UseSkillFlag && skill.iID != SKILLID_DefaultAttack;
        DrawSkill(r, skill, blocked ? 0xFF6A5050 : 0xFFFFFFFF);
        if (&skill == USESKILLS.pRightSkill) border = gold;
        else if (&skill == USESKILLS.pLeftSkill) border = 0xFF7FB8FF;
        if (cooldown.Running() && skill.iID != SKILLID_DefaultAttack)
        {
            DrawSweep({r.iX + 1, r.iY + 1, r.iWidth - 2, r.iHeight - 2}, cooldown.left, 0x90000000);
            Outlined(timeFont, r, TimeText(cooldown.seconds).c_str(), 0xFFFFFFFF, DT_CENTER | DT_VCENTER);
        }
        // The same skill can be in two slots, so only the first pass over a flash may end it.
        DWORD cast = cooldown.cast, ready = cooldown.ready;
        DrawFlash(r, cast, 220, 170, 0xFFFFFF, now);
        DrawFlash(r, ready, 450, 190, 0xFFE9A8, now);
    }
    else if (slot.kind == Slot::ItemSlot && !dragged)
    {
        DrawContent(r, slot);
        const int count = CountItem(INVENTORYITEMS, slot.id) + CountItem(TEMPINVENTORYITEMS, slot.id);
        if (ActiveForce(slot.id))
        {
            const float seconds = ForceSeconds(), left = min(1.0f, seconds / CHARACTERGAME->dwForceOrbTotalDuration);
            border = mint;
            DrawSweep({r.iX + 1, r.iY + 1, r.iWidth - 2, r.iHeight - 2}, 1 - left, 0x70000000);
            Outlined(timeFont, r, TimeText(seconds).c_str(), mint, DT_CENTER | DT_VCENTER);
        }
        else if (!count) Fill({r.iX + 1, r.iY + 1, r.iWidth - 2, r.iHeight - 2}, 0x80000000);
        Outlined(keyFont, {r.iX, r.iY + r.iHeight - 15, r.iWidth - 3, 14}, FormatString("%d", count), count ? 0xFFFFFFFF : 0xFFE08070, DT_RIGHT);
    }
    DrawBorder(r, border);
    Outlined(keyFont, {r.iX + 3, r.iY + 2, r.iWidth - 4, 14}, labels[i], 0xFFE6E0D2, DT_LEFT);
}

void DrawTip(Rectangle2D box, int i)
{
    const Slot slot = Get(i);
    std::string text;
    if (slot.kind == Slot::SkillSlot)
    {
        const int index = FindSkill(slot.id);
        const Skill& skill = SKILLSCHARACTER[index];
        text = skill.szName;
        if (skill.iID != SKILLID_DefaultAttack)
        {
            text += FormatString("  Lv %d", skill.iLevel);
            if (cooldowns[index].Running()) text += "  -  ready in " + TimeText(cooldowns[index].seconds) + (cooldowns[index].seconds < 60 ? "s" : "");
            else if (!skill.UseSkillFlag) text += "  -  cannot be used with this weapon";
        }
    }
    else if (slot.kind == Slot::ItemSlot) text = ItemName(slot.id);
    else text = std::string("Drag a skill or a usable item here, or point at it and press ") + labels[i];
    const int width = FONTHANDLER->GetWidthText(TextFont(), text.c_str(), int(text.size())) + 20;
    const auto r = SlotBox(box, i);
    const int x = max(2, min(r.iX + Size / 2 - width / 2, RESOLUTION_WIDTH - width - 2));
    const int y = box.iY >= 34 ? box.iY - 32 : box.iY + Height + 6;
    RoundedPanel({x, y, width, 26}, 0xF0101E2B);
    Label({x, y, width, 26}, text.c_str(), slot.kind ? gold : pale, true);
}

void UpdateDrag(DWORD now)
{
    if (!drag.kind) return;
    // The release can happen outside the window. Its message can also arrive after this frame.
    if (MouseDown()) drag.released = 0;
    else if (!drag.released) drag.released = now;
    else if (now - drag.released > 300)
    {
        if (drag.kind == Drag::Bar) Save();
        drag = Drag();
        return;
    }
    const auto* at = MOUSEHANDLER->GetPosition();
    if (abs(at->iX - drag.startX) > 4 || abs(at->iY - drag.startY) > 4) drag.moved = true;
    if (drag.kind == Drag::Bar && drag.moved && !drag.released)
    {
        barX = drag.barX + at->iX - drag.startX;
        barY = drag.barY + at->iY - drag.startY;
        screenWidth = RESOLUTION_WIDTH;
        screenHeight = RESOLUTION_HEIGHT;
        KeepVisible(barX, barY, Width, Height);
    }
}
}

bool Hovered() { return Visible() && Hover(Box()); }

void Render()
{
    if (!Visible())
    {
        drag = Drag();
        return;
    }
    if (profile != int(UNITDATA->iID))
    {
        LeaveWorld();
        profile = UNITDATA->iID;
        Load();
    }
    const DWORD now = TICKCOUNT;
    for (int i = 0; i < Slots; ++i) if (!(GetAsyncKeyState(keys[i]) & 0x8000)) down[i] = false;
    for (int i = 0; i < SkillCount; ++i)
    {
        if (Usable(SKILLSCHARACTER[i])) UpdateCooldown(cooldowns[i], SKILLSCHARACTER[i], now);
        else cooldowns[i] = Cooldown();
    }
    // A skill that the game itself put on F1 to F8 replaces the item there.
    for (int i = 0; i < NativeSlots; ++i)
        if (saved[i].kind && Get(i).kind == Slot::SkillSlot) saved[i] = Slot();
    UpdateDrag(now);

    const auto box = Box();
    if (!Locked())
    {
        const Rectangle2D grip(box.iX, box.iY, Grip - 2, Height);
        const bool lit = drag.kind == Drag::Bar || (!drag.kind && Hover(grip));
        Fill(grip, Shade);
        for (int y = Height / 2 - 14; y <= Height / 2 + 14; y += 7) Fill({grip.iX + 3, grip.iY + y, 4, 2}, lit ? gold : 0xFF8A7F6B);
    }
    for (int i = 0; i < Slots; ++i) DrawSlot(SlotBox(box, i), i, now);

    if (drag.moved && (drag.kind == Drag::FromSlot || drag.kind == Drag::FromSkills))
    {
        const auto* at = MOUSEHANDLER->GetPosition();
        DrawContent({at->iX - Size / 2, at->iY - Size / 2, Size, Size}, drag.content, 0xD0FFFFFF);
    }
    else if (!drag.kind && !MESSAGEBOX->IsOpen())
    {
        const int over = SlotAt(box);
        if (over >= 0) DrawTip(box, over);
    }
}

void LeaveWorld()
{
    for (auto& icon : icons) if (icon.second) UI::ImageLoader::DeleteImage(icon.second);
    icons.clear();
    for (auto& cooldown : cooldowns) cooldown = Cooldown();
    for (auto& slot : saved) slot = Slot();
    drag = Drag();
    profile = 0;
}

bool Wants(CKeyboard* keyboard)
{
    if (keyboard->GetEvent() != EKeyboardEvent::KeyDown) return false;
    const int slot = SlotOf(keyboard->GetKey());
    if (slot < 0 || !Visible() || !profile || Typing() || keyboard->IsKeyDown(VK_CONTROL) || keyboard->IsKeyDown(VK_MENU)) return false;
    if (Pointed().kind) return true;
    return Get(slot).kind && !(slot < NativeSlots && HoldingSkill());
}

bool OnKeyPress(CKeyboard* keyboard)
{
    if (!Wants(keyboard)) return false;
    const int i = SlotOf(keyboard->GetKey());
    if (down[i]) return true;               // Repeated by Windows while the key is held
    down[i] = true;
    if (const Slot pointed = Pointed(); pointed.kind)
    {
        Assign(i, pointed);
        // Releasing the mouse button would also select the skill.
        if (pointed.kind == Slot::SkillSlot && HoldingSkill()) SKILL_SHORTCUT_CLICK = 1;
        return true;
    }
    const Slot slot = Get(i);
    if (slot.kind == Slot::SkillSlot) Select(slot, slot.side);
    else UseItem(slot.id);
    return true;
}

bool OnMouseClick(CMouse* mouse)
{
    if (!Visible() || !profile) return false;
    const auto event = mouse->GetEvent();
    const auto box = Box();
    const int over = SlotAt(box);
    if (event == EMouseEvent::ClickUpL)
    {
        const Drag done = drag;
        drag = Drag();
        switch (done.kind)
        {
            case Drag::Bar: Save(); return true;
            case Drag::FromSlot:
                if (!done.moved)
                {
                    if (done.content.kind == Slot::SkillSlot) Select(done.content, LeftSide);
                    else UseItem(done.content.id);
                }
                else if (over >= 0) Swap(done.from, over);
                else if (!Hover(box)) Assign(done.from, Slot());
                return true;
            case Drag::FromSkills:
                if (done.moved && over >= 0) Assign(over, done.content);
                return false;               // The skill window got the press
        }
        return over >= 0 && PlaceCursorItem(over);
    }
    if (event == EMouseEvent::ClickDownL)
    {
        Drag next;
        next.startX = MOUSEHANDLER->GetPosition()->iX;
        next.startY = MOUSEHANDLER->GetPosition()->iY;
        next.barX = box.iX;
        next.barY = box.iY;
        if (!Hover(box))
        {
            next.content = HoveredSkill(false);
            if (next.content.kind) next.kind = Drag::FromSkills;
            drag = next;
            return false;
        }
        if (MESSAGEBOX->IsOpen() || PlaceCursorItem(over)) return true;
        if (over >= 0)
        {
            next.content = Get(over);
            next.from = over;
            if (next.content.kind) next.kind = Drag::FromSlot;
        }
        else if (!Locked() && MOUSEHANDLER->GetPosition()->iX < box.iX + Grip) next.kind = Drag::Bar;
        drag = next;
        return true;
    }
    if (event == EMouseEvent::ClickDownR && Hover(box))
    {
        // Items need a left click, so a right click in a fight does not waste them.
        const Slot slot = over >= 0 ? Get(over) : Slot();
        if (slot.kind == Slot::SkillSlot) Select(slot, RightSide);
        return true;
    }
    return false;
}
}
