#include "stdafx.h"
#include "QuestNavigator.h"
#include "QuestNavigatorRules.h"
#include "HudPanel.h"
#include "CQuestGame.h"
#include "../../shared/MorionPromotion.h"
#include "../../shared/RoyalAmulet.h"

namespace QuestNavigator
{
namespace
{
using namespace QuestNavigatorRules;
constexpr int ArrowWidth = 64, ArrowHeight = 48;
constexpr DWORD labelColor = 0xFFFFB45A;

// Server data for the selected quest.
QuestNavigation::Result data;
int quest = 0, monster = 0;
bool received = false;
int attempts = 0;
DWORD requested = 0;

struct Target
{
    Place place, waypoint;  // waypoint: where to walk now, the goal or the way to the next map
    float beyond = 0;       // Distance left after the waypoint
    bool arrow = false;
    std::string name, note;
} target;

DWORD updated = 0;
int unitID = 0;                 // Live monster being followed
std::vector<DWORD> visited;     // When each spawn point was found empty
int cameraX = 0, cameraZ = 0;

LPDIRECT3DTEXTURE9 texture = nullptr;
float angle = 0, drawnAngle = 1000;
DWORD turned = 0;

struct Want
{
    int monster;
    std::string name;
};

Place Player()
{
    return {MAP_ID, UNITDATA->sPosition.iX / 256.0f, UNITDATA->sPosition.iZ / 256.0f};
}

const char* MapName(int map)
{
    return map >= 0 && map < NUM_MAPS ? pszaMapsName[map] : "Unknown";
}

// Warp Gates open with the wings. Each one adds destinations.
int WingTier()
{
    int tier = 0;
    for (auto page : {INVENTORYITEMS, TEMPINVENTORYITEMS})
        for (int i = 0; i < INVENTORY_DATACOUNT; ++i)
            if (page[i].bValid && page[i].sBaseItemID.ToItemType() == ITEMTYPE_Wing)
                tier = max(tier, int(page[i].sBaseItemID.ToInt() >> 8 & 0xFF));
    return tier;
}

const Teleport* WarpGate(const BaseMap& map)
{
    for (int i = 0; i < map.iWarpGateCount && i < MAX_BORDERMAP; ++i)
        if (map.saWarpGate[i].iEffect == TELEPORTTYPE_WarpGate && map.saWarpGate[i].iOutFieldCount > 0)
            return &map.saWarpGate[i];
    return nullptr;
}

std::vector<Portal> Portals()
{
    static const struct { int map, tier, level; } destinations[] = {
        {MAPID_RicartenTown, 1, 0}, {MAPID_PillaiTown, 1, 0}, {MAPID_BambooForest, 1, 0}, {MAPID_LandOfDusk, 1, 0},
        {MAPID_RuinenVillage, 2, 0}, {MAPID_NaviskoTown, 3, 0}, {MAPID_ForbiddenLand, 4, 55},
        {MAPID_Eura, 5, 90}, {MAPID_LandOfChaos, 6, 95}};
    std::vector<Portal> portals;
    const int level = UNITDATA->sCharacterData.iLevel, wing = WingTier();
    const BaseMap* maps = MAPGAME->pcaBaseMap;
    const auto place = [](int map, int x, int z) { return Place{map, x / 256.0f, z / 256.0f}; };
    for (int id = 0; id < NUM_MAPS; ++id)
    {
        const BaseMap& map = maps[id];
        for (int i = 0; i < map.iBorderCount && i < MAX_BORDERMAP; ++i)
        {
            const auto& border = map.saFieldBorder[i];
            if (!border.pcMap || border.pcMap->iMapID == id || level < border.pcMap->iLevel) continue;
            // Borders are the only positions stored without the fraction.
            const float x = float(border.iX), z = float(border.iZ);
            portals.push_back({{id, x, z}, {border.pcMap->iMapID, x, z}});
        }
        for (int i = 0; i < map.iWarpGateCount && i < MAX_BORDERMAP; ++i)
        {
            const auto& warp = map.saWarpGate[i];
            if (level < warp.iLevel) continue;
            for (int j = 0; j < warp.iOutFieldCount && j < MAX_BORDERMAP; ++j)
            {
                const auto& exit = warp.saOutFieldBorder[j];
                if (exit.pcMap && exit.pcMap->iMapID != id)
                    portals.push_back({place(id, warp.iX, warp.iZ), place(exit.pcMap->iMapID, exit.iX, exit.iZ)});
            }
        }
        if (const auto* gate = WarpGate(map))
            for (const auto& destination : destinations)
            {
                const auto* other = WarpGate(maps[destination.map]);
                if (destination.map == id || wing < destination.tier || level < destination.level || !other) continue;
                const auto& exit = other->saOutFieldBorder[0];
                portals.push_back({place(id, gate->iX, gate->iZ), place(destination.map, exit.iX, exit.iZ), true});
            }
    }
    return portals;
}

bool Matches(const Want& want, const UnitData& unit)
{
    const int id = unit.sCharacterData.iUniqueMonsterID;
    return want.monster ? want.monster == id : id != VAMPBEE_MONSTER_ID;
}

// The nearest wanted monster in sight. Keeps the current one unless another is clearly closer.
UnitData* Nearest(QuestData& goal, const std::vector<Want>& wants, std::string& name)
{
    UnitData* best = nullptr;
    float nearest = 0;
    for (int i = 0; i < MAX_UNITS; ++i)
    {
        auto& unit = UNITGAME->pcaUnitData[i];
        if (!unit.bActive || !unit.iID || !unit.IsNonPlayerMonster() || !unit.psModelAnimation ||
            unit.psModelAnimation->iType == ANIMATIONTYPE_Die || unit.GetCurrentHealth() <= 0 ||
            !goal.IsInArea(MAP_ID, unit.sPosition.iX, unit.sPosition.iZ)) continue;
        for (const auto& want : wants)
        {
            if (!Matches(want, unit)) continue;
            const Place place{MAP_ID, unit.sPosition.iX / 256.0f, unit.sPosition.iZ / 256.0f};
            const float distance = Distance(Player(), place) * (unit.iID == unitID ? 0.7f : 1.0f);
            if (best && distance >= nearest) break;
            best = &unit;
            nearest = distance;
            name = want.name;
            break;
        }
    }
    return best;
}

// Picks the goal with the shortest way.
class Choice
{
    std::vector<Portal> portals = Portals();
    Routes routes{Player(), portals};
    float best = -1;

public:
    int point = -1; // Chosen spawn point

    void Try(const Place& place, const std::string& name, int spawn = -1)
    {
        const auto route = routes.To(place);
        if (route.distance < 0) return;
        // The last goal gets a small bonus, so the arrow does not flip between equal ways.
        const bool same = target.arrow && target.place.map == place.map && target.place.x == place.x && target.place.z == place.z;
        const float score = same ? route.distance * 0.85f : route.distance;
        if (best >= 0 && score >= best) return;
        best = score;
        point = spawn;
        next.place = place;
        next.name = name;
        next.arrow = true;
        next.note.clear();
        next.waypoint = place;
        if (route.portal >= 0)
        {
            const auto& portal = portals[route.portal];
            next.waypoint = portal.from;
            next.note = FormatString(portal.gate ? "Take the Warp Gate to %s" : "Go to %s", MapName(portal.to.map));
        }
        next.beyond = route.distance - Distance(Player(), next.waypoint);
    }

    Target next;
};

void FindNpc(int role)
{
    Choice choice;
    for (int i = 0; i < data.npcs; ++i)
        if (data.npc[i].role == role)
        {
            const auto& npc = data.npc[i];
            if (choice.next.name.empty())
            {
                choice.next.name = npc.name;
                choice.next.note = FormatString("%s: no known way from here", MapName(npc.map));
            }
            choice.Try({npc.map, float(npc.x), float(npc.z)}, npc.name);
        }
    if (choice.next.name.empty()) choice.next.name = "Location unknown";
    target = choice.next;
}

void FindMonsters(QuestData& goal, const std::vector<Want>& wants)
{
    std::string name;
    if (auto* unit = Nearest(goal, wants, name))
    {
        unitID = unit->iID;
        target = Target{};
        target.place = target.waypoint = {MAP_ID, unit->sPosition.iX / 256.0f, unit->sPosition.iZ / 256.0f};
        target.name = name;
        target.arrow = true;
        return;
    }
    unitID = 0;
    // Nothing at the spawn point that was reached: lead to the next one.
    constexpr DWORD Again = 90 * 1000;
    for (int i = 0; i < data.points; ++i)
        if (Distance(Player(), {MAP_ID, float(data.point[i].x), float(data.point[i].z)}) < 250) visited[i] = TICKCOUNT;

    Choice choice;
    for (const bool all : {false, true})
    {
        for (int i = 0; i < data.hunts; ++i)
        {
            const auto& hunt = data.hunt[i];
            const auto want = std::find_if(wants.begin(), wants.end(), [&](const Want& w) { return w.monster == hunt.monster; });
            if (want == wants.end()) continue;
            if (choice.next.name.empty())
            {
                choice.next.name = want->name;
                choice.next.note = FormatString("%s: no known way from here", MapName(hunt.map));
            }
            if (!hunt.count)
            {
                auto& center = MAPGAME->pcaBaseMap[hunt.map].GetCenter();
                choice.Try({hunt.map, float(center.iX), float(center.iY)}, want->name);
            }
            for (int j = hunt.first; j < hunt.first + hunt.count; ++j)
                if (all || !visited[j] || TICKCOUNT - visited[j] > Again)
                    choice.Try({hunt.map, float(data.point[j].x), float(data.point[j].z)}, want->name, j);
        }
        if (choice.next.arrow) break;
    }
    if (choice.next.name.empty())
    {
        choice.next.name = wants.front().name;
        choice.next.note = "Location unknown";
    }
    target = choice.next;
}

// Some goals are only known here: the recipe, the Royal Amulet of this level and the trial weapon.
int OwnMonster(QuestData& goal)
{
    if (const auto* recipe = MorionPromotion::Delivery(goal.GetID())) return recipe->monster;
    if (RoyalAmulet::isQuest(goal.GetID())) return RoyalAmulet::forLevel(UNITDATA->sCharacterData.iLevel).monster;
    return goal.HasOtherRequirements() && !goal.IsOtherRequirementsFinished() ? TrialMonster() : 0;
}

void Update(QuestData& goal)
{
    std::vector<Want> wants;
    if (const auto* recipe = MorionPromotion::Delivery(goal.GetID()))
    {
        if (ITEMHANDLER->GetItemAmountByCode(recipe->product)) return FindNpc(QuestNavigation::HandIn);
        if (ITEMHANDLER->GetItemAmountByCode(recipe->ingredient) >= recipe->amount) return FindNpc(QuestNavigation::Craft);
        wants.push_back({recipe->monster, recipe->ingredientName});
        return FindMonsters(goal, wants);
    }
    if (goal.IsFinished()) return FindNpc(QuestNavigation::HandIn);
    if (RoyalAmulet::isQuest(goal.GetID()))
    {
        const auto& amulet = RoyalAmulet::forLevel(UNITDATA->sCharacterData.iLevel);
        wants.push_back({amulet.monster, amulet.name});
        return FindMonsters(goal, wants);
    }
    std::string missing;
    for (int i = 0; i < QUEST_MONSTERITEM_MAX && goal.GetMonstersReq(i) > 0; ++i)
        if (goal.GetMonsterKilledAmount(i) < goal.GetMonstersReq(i))
            wants.push_back({goal.GetMonsterID(i), goal.GetMonsterName(i)});
    for (int i = 0; i < QUEST_MONSTERITEM_MAX && goal.GetItemsReq(i) > 0; ++i)
    {
        if (goal.GetItemsCollected(i) >= goal.GetItemsReq(i)) continue;
        missing = goal.GetItemName(i);
        for (int j = 0; j < data.hunts; ++j)
            if (data.hunt[j].item == i) wants.push_back({data.hunt[j].monster, missing});
    }
    if (wants.empty() && missing.empty() && goal.HasOtherRequirements())
    {
        if (const int trial = TrialMonster())
        {
            const auto name = QUESTGAMEHANDLER->GetQuestMonsterNameFromID(trial);
            wants.push_back({trial, name.empty() ? "Trial target" : name});
        }
        else missing = "Equip your trial weapon";
    }
    if (!wants.empty()) return FindMonsters(goal, wants);
    target = Target{};
    target.name = missing.empty() ? goal.GetName() : missing;
    target.note = missing == "Equip your trial weapon" ? "" : "Location unknown";
}

void Ask(QuestData& goal)
{
    const int own = OwnMonster(goal);
    if (quest != goal.GetID() || monster != own)
    {
        quest = goal.GetID();
        monster = own;
        received = false;
        attempts = 0;
        requested = updated = 0;
        unitID = 0;
        target = Target{};
    }
    if (received || attempts >= 3 || (attempts && TICKCOUNT - requested < 5000) || !SOCKETG) return;
    ++attempts;
    requested = TICKCOUNT;
    QuestNavigation::Request request;
    request.quest = quest;
    request.monster = monster;
    SENDPACKETG(reinterpret_cast<Packet*>(&request), TRUE);
}

void DrawArrowAt(int x, int y)
{
    const Place player = Player();
    const float wanted = atan2f(target.waypoint.x - player.x, target.waypoint.z - player.z) -
        atan2f(UNITDATA->sPosition.iX / 256.0f - cameraX / 256.0f, UNITDATA->sPosition.iZ / 256.0f - cameraZ / 256.0f);
    // Turn smoothly when the goal changes.
    const DWORD passed = TICKCOUNT - turned;
    turned = TICKCOUNT;
    const float difference = remainderf(wanted - angle, 2 * D3DX_PI);
    angle = remainderf(passed > 500 ? wanted : angle + difference * (1 - expf(-float(passed) / 90)), 2 * D3DX_PI);

    if (!texture)
    {
        drawnAngle = 1000;
        if (FAILED(D3DXCreateTexture(GRAPHICENGINE->GetDevice(), ArrowWidth, ArrowHeight, 1, 0, D3DFMT_A8R8G8B8,
            D3DPOOL_MANAGED, &texture))) { texture = nullptr; return; }
    }
    if (fabsf(remainderf(angle - drawnAngle, 2 * D3DX_PI)) > 0.01f || drawnAngle > 100)
    {
        D3DSURFACE_DESC size;
        D3DLOCKED_RECT locked;
        unsigned pixels[ArrowWidth * ArrowHeight];
        DrawArrow(angle, pixels, ArrowWidth, ArrowHeight);
        if (FAILED(texture->GetLevelDesc(0, &size)) || size.Width < ArrowWidth || size.Height < ArrowHeight ||
            FAILED(texture->LockRect(0, &locked, nullptr, 0))) return;
        for (UINT row = 0; row < size.Height; ++row)
        {
            auto* line = static_cast<BYTE*>(locked.pBits) + row * locked.Pitch;
            ZeroMemory(line, size.Width * sizeof(unsigned));
            if (row < ArrowHeight) CopyMemory(line, pixels + row * ArrowWidth, ArrowWidth * sizeof(unsigned));
        }
        texture->UnlockRect(0);
        drawnAngle = angle;
    }
    UI::ImageRender::Render(texture, x - ArrowWidth / 2, y, ArrowWidth, ArrowHeight, 0, 0, 0xFFFFFFFF);
}
}

int TrialMonster()
{
    const int slot = INVENTORYITEMSLOT[ITEMSLOT_RightHand - 1].iItemIndex;
    if (slot <= 0 || slot > INVENTORY_DATACOUNT) return 0;
    const auto& equipped = INVENTORYITEMS[slot - 1];
    const auto& weapon = equipped.sItem;
    return equipped.bValid && weapon.eCraftType == ITEMCRAFTTYPE_QuestWeapon && weapon.sMatureBar.sCur > 0 &&
        weapon.uQuestMonId != QUEST_MONSTERID_ANY ? int(weapon.uQuestMonId) : 0;
}

void SetCamera(int x, int z)
{
    cameraX = x;
    cameraZ = z;
}

void Receive(const QuestNavigation::Result& result)
{
    if (result.quest != quest || result.monster != monster) return;
    data = QuestNavigation::Result{};
    CopyMemory(&data, &result, result.Size());
    visited.assign(data.points, 0);
    received = true;
    updated = 0;
}

void Render(int id)
{
    auto* goal = CQUESTGAME->GetQuestInstance()->GetQuest(id);
    if (!goal) return;
    Ask(*goal);
    if (received && (!updated || TICKCOUNT - updated >= 200))
    {
        updated = TICKCOUNT;
        Update(*goal);
    }
    const int x = RESOLUTION_WIDTH / 2, y = RESOLUTION_HEIGHT / 5;
    std::string label = target.name, note = target.note;
    if (!received)
    {
        label = goal->GetName();
        note = attempts >= 3 && TICKCOUNT - requested > 5000 ? "The navigator is unavailable" : "Finding the way...";
    }
    else if (target.arrow)
    {
        DrawArrowAt(x, y);
        label = FormatString("%s  -  %dm", target.name.c_str(), int(Distance(Player(), target.waypoint) + target.beyond));
    }
    HudPanel::Serif({x - 300, y + ArrowHeight + 4, 600, 24}, label.c_str(), labelColor, 17, DT_CENTER);
    if (note.empty()) return;
    HudPanel::Caption({x - 299, y + ArrowHeight + 27, 600, 18}, note.c_str(), 0xE0000000, DT_CENTER);
    HudPanel::Caption({x - 300, y + ArrowHeight + 26, 600, 18}, note.c_str(), HudPanel::pale, DT_CENTER);
}
}
