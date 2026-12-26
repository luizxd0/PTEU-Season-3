#include "stdafx.h"
#include "QuestNavigator.h"
#include "QuestNavigatorRules.h"
#include "HudPanel.h"
#include "AutoWalk.h"
#include "AutoPlay.h"
#include "QuestTracker.h"
#include <set>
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
constexpr float UnitsPerMetre = 25; // A character is about 45 units tall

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
    bool gate = false;      // The waypoint is a Warp Gate
    int spawn = -1;         // The spawn point, when no monster is in sight
    bool hunt = false;      // Monsters are the goal, not an NPC
    bool search = false;    // On the right map, but no monster is in sight
    int firstGate = -1;     // The map of the first teleport on the way
    std::string name, note;
    AutoWalk::Destination walk;
} target;

DWORD updated = 0;
int unitID = 0;                 // Live monster being followed
std::vector<DWORD> visited;     // When each spawn point was last seen empty
std::vector<DWORD> inSight;     // Since when each spawn point is close enough to see its monsters
int revisit = -1;               // The point to look at again after all were empty
int cameraX = 0, cameraZ = 0;

LPDIRECT3DTEXTURE9 texture = nullptr;
float angle = 0, drawnAngle = 1000;
DWORD turned = 0;

struct AutoWalkState
{
    bool active = false, planning = false;
    bool hunting = false;       // Together with Auto Play
    bool paused = false;        // Auto Play goes on after a map that does not allow it
    DWORD arrived = 0, told = 0;
    DWORD busy = 0, changed = 0, excluded = 0, lost = 0;
    std::set<int> over;         // Quests that are done or cannot be hunted for
    std::vector<int> distant;   // Quests that need a teleport, for the end
    bool chained = false;       // Not the quest the player selected
    int failures = 0;
    std::string message;
    std::vector<Place> portals; // Without a walkable way
    std::vector<int> monsters;
} walk;
bool resume = false;            // Start again together with Auto Play
bool played = false;            // Auto Play was running in the last frame

// A place instead of the quest: a shop to follow the arrow to, or a spot on the minimap to walk to.
struct
{
    bool active = false, walking = false;
    Target target;
    std::string name;
    DWORD updated = 0;
    Place blocked;              // Where the walk started or was blocked the last time
    int failures = 0;
} custom;

// Which Warp Gates count: the ones the player can use, none while walking, or all to give advice.
enum class Gates { Usable, None, All } gates = Gates::Usable;

struct Want
{
    int monster;
    std::string name;
};
std::vector<Want> hunted;       // The monsters the goal needs now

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

bool Unwalkable(const Place& place)
{
    return walk.active && std::any_of(walk.portals.begin(), walk.portals.end(), [&](const Place& other)
        { return other.map == place.map && Distance(other, place) < 1; });
}

std::vector<Portal> Portals()
{
    static const struct { int map, tier, level; } destinations[] = {
        {MAPID_RicartenTown, 1, 0}, {MAPID_PillaiTown, 1, 0}, {MAPID_BambooForest, 1, 0}, {MAPID_LandOfDusk, 1, 0},
        {MAPID_RuinenVillage, 2, 0}, {MAPID_NaviskoTown, 3, 0}, {MAPID_ForbiddenLand, 4, 55},
        {MAPID_Eura, 5, 90}, {MAPID_LandOfChaos, 6, 95}};
    std::vector<Portal> portals;
    const int level = UNITDATA->sCharacterData.iLevel, wing = gates == Gates::All ? 99 : WingTier();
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
            if (Unwalkable({id, x, z})) continue;
            portals.push_back({{id, x, z}, {border.pcMap->iMapID, x, z}});
        }
        for (int i = 0; i < map.iWarpGateCount && i < MAX_BORDERMAP; ++i)
        {
            const auto& warp = map.saWarpGate[i];
            if (level < warp.iLevel || Unwalkable(place(id, warp.iX, warp.iZ))) continue;
            for (int j = 0; j < warp.iOutFieldCount && j < MAX_BORDERMAP; ++j)
            {
                const auto& exit = warp.saOutFieldBorder[j];
                if (exit.pcMap && exit.pcMap->iMapID != id)
                    portals.push_back({place(id, warp.iX, warp.iZ), place(exit.pcMap->iMapID, exit.iX, exit.iZ),
                        false, warp.iSize / 256.0f, warp.iY >> 8, warp.iY ? warp.iHeight >> 8 : 0});
            }
        }
        if (const auto* gate = gates == Gates::None ? nullptr : WarpGate(map))
            for (const auto& destination : destinations)
            {
                const auto* other = WarpGate(maps[destination.map]);
                if (destination.map == id || wing < destination.tier || level < destination.level || !other) continue;
                const auto& exit = other->saOutFieldBorder[0];
                portals.push_back({place(id, gate->iX, gate->iZ), place(destination.map, exit.iX, exit.iZ),
                    true, gate->iSize / 256.0f, gate->iY >> 8, gate->iY ? gate->iHeight >> 8 : 0});
            }
    }
    return portals;
}

bool Matches(const Want& want, const UnitData& unit)
{
    const int id = unit.sCharacterData.iUniqueMonsterID;
    return want.monster ? want.monster == id : id != VAMPBEE_MONSTER_ID;
}

// The server reports a living monster every one or two seconds within 54 metres. Bosses, and Wolverines
// at night, are reported on the whole map, about every four seconds. The client keeps a monster for
// 16 seconds after the last report and never hears of a death beyond 33 metres.
bool Reported(const UnitData& unit)
{
    const bool everywhere = unit.sCharacterData.sMonsterClass == EMonsterClass::Boss ||
        unit.sCharacterData.iMonsterEffectID == MONSTEREFFECTID_WOLVERLIN;
    return int(TICKCOUNT - unit.dwLastActiveTime) < (everywhere ? 10000 : 4500);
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
            !Reported(unit) || unit.sCharacterData.sMapID != MAP_ID ||
            !goal.IsInArea(MAP_ID, unit.sPosition.iX, unit.sPosition.iZ) ||
            (walk.active && std::count(walk.monsters.begin(), walk.monsters.end(), unit.iID))) continue;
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
    void Try(const Place& place, const std::string& name, int spawn = -1)
    {
        const auto route = routes.To(place);
        if (route.distance < 0) return;
        // The last goal gets a small bonus, so the arrow does not flip between equal ways.
        const bool same = target.arrow && target.place.map == place.map && target.place.x == place.x && target.place.z == place.z;
        const float score = same ? route.distance * 0.85f : route.distance;
        if (best >= 0 && score >= best) return;
        best = score;
        next.place = place;
        next.spawn = spawn;
        next.name = name;
        next.arrow = true;
        next.note.clear();
        next.waypoint = place;
        next.gate = false;
        next.firstGate = route.gate >= 0 ? portals[route.gate].to.map : -1;
        next.walk = AutoWalk::Destination{};
        if (route.portal >= 0)
        {
            const auto& portal = portals[route.portal];
            next.waypoint = portal.from;
            next.gate = portal.gate;
            if (portal.gate) next.note = FormatString("Teleport to %s first, at this Warp Gate", MapName(portal.to.map));
            else if (next.firstGate >= 0)
                next.note = FormatString("Go to %s, then teleport to %s", MapName(portal.to.map), MapName(next.firstGate));
            else next.note = FormatString("Go to %s", MapName(portal.to.map));

            auto& way = next.walk;
            way.radius = portal.size > 0 ? portal.size * 0.6f : 100;
            way.y = portal.y;
            way.height = portal.height;
            way.portal = portal.size > 0 && !portal.gate;
            if ((walk.active || custom.walking) && portal.size <= 0)
            {
                const auto onward = Routes(portal.to, portals).To(place);
                const Place& after = onward.portal >= 0 ? portals[onward.portal].from : place;
                way.next = portal.to.map;
                way.nextX = after.x;
                way.nextZ = after.z;
            }
        }
        next.walk.map = next.waypoint.map;
        next.walk.x = next.waypoint.x;
        next.walk.z = next.waypoint.z;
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
    hunted = wants;
    std::string name;
    if (auto* unit = Nearest(goal, wants, name))
    {
        unitID = unit->iID;
        target = Target{};
        target.place = target.waypoint = {MAP_ID, unit->sPosition.iX / 256.0f, unit->sPosition.iZ / 256.0f};
        target.name = name;
        target.arrow = target.hunt = true;
        target.walk.map = MAP_ID;
        target.walk.x = target.place.x;
        target.walk.z = target.place.z;
        target.walk.y = unit->sPosition.iY >> 8;
        target.walk.height = 48;
        target.walk.radius = 70;
        std::fill(inSight.begin(), inSight.end(), 0);
        revisit = -1;
        return;
    }
    unitID = 0;
    const auto wanted = [&](const QuestNavigation::Hunt& hunt)
    {
        return std::find_if(wants.begin(), wants.end(), [&](const Want& w) { return w.monster == hunt.monster; });
    };
    // Monsters are visible up to 54 metres away and stay within 14 metres of their spawn point.
    // A point this close without one is empty, so there is no need to walk up to it.
    constexpr float Sight = 40 * UnitsPerMetre;
    constexpr DWORD Settle = 3000, Again = 90 * 1000;
    const DWORD now = max(DWORD(1), DWORD(TICKCOUNT));
    const bool once = walk.active && !walk.hunting;
    bool here = false;
    int oldest = -1;
    bool canRevisit = false;
    for (int i = 0; i < data.hunts; ++i)
    {
        const auto& hunt = data.hunt[i];
        if (hunt.map != MAP_ID || wanted(hunt) == wants.end()) continue;
        here = true;
        for (int j = hunt.first; j < hunt.first + hunt.count; ++j)
        {
            const float distance = Distance(Player(), {MAP_ID, float(data.point[j].x), float(data.point[j].z)});
            if (distance > Sight) inSight[j] = 0;
            else if (!inSight[j]) inSight[j] = now;
            else if (now - inSight[j] >= Settle) visited[j] = now;
            if (j == revisit && !once && distance < 250) revisit = -1;
            canRevisit |= j == revisit;
            if (oldest < 0 || now - visited[j] > now - visited[oldest]) oldest = j;
        }
    }
    if (!canRevisit) revisit = -1;

    Choice choice;
    for (const bool all : {false, true})
    {
        // Every point of this map was empty: look again where that was longest ago.
        if (all && here && revisit < 0) revisit = oldest;
        for (int i = 0; i < data.hunts; ++i)
        {
            const auto& hunt = data.hunt[i];
            const auto want = wanted(hunt);
            // Search this map before leaving for another one.
            if (want == wants.end() || (here && hunt.map != MAP_ID)) continue;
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
            {
                // Without Auto Play each point is looked at once, so auto pathing comes to an end.
                const bool open = !visited[j] || (!once && now - visited[j] > Again);
                if (all ? !here || j == revisit : open)
                    choice.Try({hunt.map, float(data.point[j].x), float(data.point[j].z)}, want->name, j);
            }
        }
        if (choice.next.arrow)
        {
            if (!all) revisit = -1;
            break;
        }
    }
    choice.next.search = choice.next.arrow && here;
    choice.next.hunt = true;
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
    hunted.clear();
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

// Walking comes first while auto pathing is on. Otherwise the shortest way counts.
void Choose(QuestData& goal)
{
    const Target last = target;
    for (const auto allowed : {Gates::None, Gates::Usable})
    {
        if (allowed == Gates::None && !walk.active) continue;
        gates = allowed;
        target = last;
        Update(goal);
        if (target.arrow) break;
    }
    if (!target.arrow)
    {
        // A better wing or a Teleport Core may still help.
        Target none = target;
        gates = Gates::All;
        Update(goal);
        if (target.arrow && target.firstGate >= 0)
            none.note = FormatString("%s: teleport to %s first", MapName(target.place.map), MapName(target.firstGate));
        target = none;
    }
    gates = Gates::Usable;
}

void Ask(QuestData& goal)
{
    const int own = OwnMonster(goal);
    if (quest != goal.GetID() || monster != own)
    {
        if (quest != goal.GetID())
        {
            StopWalk();
            resume = false;
        }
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

void DrawArrowAt(int x, int y, const Target& target)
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

bool Refresh(int id)
{
    auto* goal = CQUESTGAME->GetQuestInstance()->GetQuest(id);
    if (!goal) return false;
    Ask(*goal);
    if (received && (!updated || TICKCOUNT - updated >= 200))
    {
        updated = TICKCOUNT;
        Choose(*goal);
    }
    return true;
}

void FindWaypoint()
{
    if (custom.updated && TICKCOUNT - custom.updated < 200) return;
    custom.updated = max(DWORD(1), DWORD(TICKCOUNT));
    const Place goal = custom.target.place;
    gates = custom.walking ? Gates::None : Gates::Usable;
    Choice choice;
    choice.Try(goal, custom.name);
    gates = Gates::Usable;
    custom.target = choice.next;
    custom.target.place = goal;
    custom.target.walk.nearest = custom.walking && !custom.target.walk.portal;
}

Rectangle2D WalkButton()
{
    return {RESOLUTION_WIDTH / 2 - 60, RESOLUTION_HEIGHT / 5 + ArrowHeight + 48, 120, 22};
}

// Selects another quest without ending the walk.
void Follow(int id)
{
    auto* goal = CQUESTGAME->GetQuestInstance()->GetQuest(id);
    if (!goal) return;
    quest = id;
    monster = OwnMonster(*goal);
    received = false;
    attempts = 0;
    requested = updated = 0;
    unitID = 0;
    target = Target{};
    hunted.clear();
    walk.portals.clear();
    walk.monsters.clear();
    walk.excluded = walk.arrived = walk.lost = 0;
    walk.failures = 0;
    AutoWalk::Stop();
    QuestTracker::Show(id);
}

bool ButtonShown() { return !custom.active && (walk.active || (received && target.arrow)); }

void Tell(const char* message)
{
    walk.message = message;
    walk.told = TICKCOUNT;
}

void StartWalk()
{
    custom.active = custom.walking = false;
    if (AutoPlay::Running() && !target.hunt) { Tell("Stop Auto Play first"); return; }
    walk = AutoWalkState{};
    walk.active = walk.planning = resume = true;
    walk.changed = TICKCOUNT;
    std::fill(visited.begin(), visited.end(), 0);
    std::fill(inSight.begin(), inSight.end(), 0);
    revisit = -1;
    updated = 0;
    if (!AutoPlay::Running()) CHARACTERGAME->CancelAttack();
    AutoWalk::Stop();
    AutoWalk::ManualMove(); // Forget the clicks before this one
}

// The quest is done or cannot be hunted for: goes on with the next one, or to the NPC after the last.
void Advance()
{
    walk.over.insert(quest);
    walk.lost = 0;
    int next = AutoPlay::NextQuest() ? QuestTracker::NextHunt(walk.over) : 0;
    walk.chained = next != 0;
    while (!next && !walk.distant.empty())
    {
        if (CQUESTGAME->GetQuestInstance()->GetQuest(walk.distant.front())) next = walk.distant.front();
        walk.distant.erase(walk.distant.begin());
    }
    if (next)
    {
        Follow(next);
        Tell("Going on with the next quest");
        return;
    }
    const int ready = QuestTracker::ReadyQuest(quest);
    if (!ready) return StopWalk("No quest left to hunt for");
    if (!AutoPlay::HandIn()) return StopWalk("Quest done. The hunt goes on here");
    AutoPlay::Finish("Quests done");
    walk.hunting = false;
    walk.changed = TICKCOUNT;
    if (ready != quest) Follow(ready);
    updated = 0;
}

// Leaves out what cannot be reached, so the next choice is another one. False when nothing is left.
bool Exclude()
{
    if (++walk.failures > 6) return false;
    walk.excluded = TICKCOUNT;
    if (Distance(target.waypoint, target.place) > 0 || target.waypoint.map != target.place.map)
        walk.portals.push_back(target.waypoint);
    else if (unitID && target.walk.height) walk.monsters.push_back(unitID);
    else if (target.spawn >= 0 && target.spawn < int(visited.size()))
    {
        visited[target.spawn] = TICKCOUNT;
        revisit = -1;
    }
    else return false;
    updated = 0;
    AutoWalk::Stop();
    return true;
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

void SetWaypoint(int map, float x, float z, const char* name)
{
    StopWalk();
    ClearWaypoint();
    custom.active = true;
    custom.name = name;
    custom.updated = 0;
    custom.target = Target{};
    custom.target.place = {map, x, z};
}

void ClearWaypoint()
{
    if (custom.walking) AutoWalk::Stop();
    custom.active = custom.walking = false;
}

void WalkTo(int map, float x, float z)
{
    if (AutoPlay::Running())
    {
        TITLEBOX("Stop Auto Play first");
        return;
    }
    SetWaypoint(map, x, z, "Marked place");
    custom.walking = true;
    custom.blocked = Player();
    custom.failures = 0;
    resume = false;
    CHARACTERGAME->CancelAttack();
    AutoWalk::ManualMove(); // Forget the clicks before this one
}

bool WalkGoal(float& x, float& z)
{
    x = custom.target.place.x;
    z = custom.target.place.z;
    return custom.active && custom.walking;
}

bool OnWaypointClick(CMouse* mouse)
{
    if (!custom.active || mouse->GetEvent() != EMouseEvent::ClickDownL || !HudPanel::Hover(WalkButton())) return false;
    ClearWaypoint();
    return true;
}

void RenderWaypoint()
{
    if (!custom.active || Game::GetGameMode() != GAMEMODE_InGame || !UNITDATA || !UNITDATA->iID) return;
    const Place goal = custom.target.place;
    if (!custom.walking && MAP_ID == goal.map && Distance(Player(), goal) < 150)
    {
        ClearWaypoint();
        TITLEBOX("You have arrived. Click the sign to open the shop.");
        return;
    }
    FindWaypoint();
    const auto& to = custom.target;
    const int x = RESOLUTION_WIDTH / 2, y = RESOLUTION_HEIGHT / 5;
    std::string label = custom.name;
    if (to.arrow)
    {
        DrawArrowAt(x, y, to);
        label = FormatString("%s  -  %dm", custom.name.c_str(), int((Distance(Player(), to.waypoint) + to.beyond) / UnitsPerMetre));
    }
    HudPanel::Serif({x - 300, y + ArrowHeight + 4, 600, 24}, label.c_str(), labelColor, 17, DT_CENTER);
    HudPanel::Caption({x - 300, y + ArrowHeight + 26, 600, 18}, to.arrow ? to.note.c_str() : FormatString("Go to %s", MapName(goal.map)), HudPanel::pale, DT_CENTER);
    HudPanel::Chip(WalkButton(), custom.walking ? "Stop pathing" : "Remove arrow", custom.walking);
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
    inSight.assign(data.points, 0);
    revisit = -1;
    received = true;
    updated = 0;
}

void StopWalk(const char* reason)
{
    if (!*reason) resume = false; // Another quest, death or leaving the world
    if (!walk.active) return;
    walk = AutoWalkState{};
    AutoWalk::Stop();
    updated = 0;
    if (*reason) Tell(reason);
}

bool Ready(QuestData& goal)
{
    if (const auto* recipe = MorionPromotion::Delivery(goal.GetID()))
        return ITEMHANDLER->GetItemAmountByCode(recipe->product) ||
            ITEMHANDLER->GetItemAmountByCode(recipe->ingredient) >= recipe->amount;
    return goal.IsFinished() != FALSE;
}

bool Pathing() { return walk.active && (walk.hunting || target.hunt); }

bool Hunts(const UnitData& unit)
{
    return Reported(unit) && unit.sCharacterData.sMapID == MAP_ID &&
        std::any_of(hunted.begin(), hunted.end(), [&](const Want& want) { return Matches(want, unit); });
}

// Every frame while walking to a place on the minimap.
void WalkToPoint()
{
    const auto end = [](const char* reason)
    {
        ClearWaypoint();
        TITLEBOX(reason);
    };
    if (Game::GetGameMode() != GAMEMODE_InGame || !SOCKETG || !SOCKETG->bConnected || DISCONNECT_TIME) return ClearWaypoint();
    // Without a map for a moment after a portal.
    if (!UNITDATA->psModelAnimation || UNITDATA->iLoadedMapIndex < 0 || UNITDATA->iLoadedMapIndex > 1 ||
        !FIELDGAME[UNITDATA->iLoadedMapIndex]) return;
    if (UNITDATA->IsDead() || CHARACTERGAME->GetCurrentHP() <= 0 || AutoPlay::Running() || AutoWalk::ManualMove())
        return ClearWaypoint();
    FindWaypoint();
    if (!custom.target.arrow) return end("No way to that place");
    const auto state = AutoWalk::Go(custom.target.walk);
    if (state == AutoWalk::State::Blocked)
    {
        // Monsters can close the way for a moment. Try again after some progress.
        const bool stuck = custom.blocked.map == MAP_ID && Distance(Player(), custom.blocked) < 50;
        if (stuck || ++custom.failures > 1) return end("No way to that place");
        custom.blocked = Player();
        AutoWalk::Stop();
        return;
    }
    if (state != AutoWalk::State::Arrived) return;
    if (Distance(Player(), custom.target.place) > 100) end("This is as close as you can get");
    else ClearWaypoint();
}

void Walk()
{
    const bool playing = AutoPlay::Running();
    if (playing && !played && resume && !walk.active && received && target.hunt && target.arrow) StartWalk();
    played = playing;
    if (custom.walking) return WalkToPoint();
    if (!walk.active) return;
    if (Game::GetGameMode() != GAMEMODE_InGame || !SOCKETG || !SOCKETG->bConnected || DISCONNECT_TIME) return StopWalk();
    // Without a map for a moment after a teleport.
    if (!UNITDATA->psModelAnimation || UNITDATA->iLoadedMapIndex < 0 || UNITDATA->iLoadedMapIndex > 1 ||
        !FIELDGAME[UNITDATA->iLoadedMapIndex]) return;
    if (UNITDATA->IsDead() || CHARACTERGAME->GetCurrentHP() <= 0) return StopWalk();
    const DWORD now = TICKCOUNT;
    if (walk.hunting && !playing)
    {
        if (!AutoPlay::Unavailable()) return StopWalk("Auto pathing stopped with Auto Play");
        // The way leads through a town. Auto Play goes on behind it.
        walk.hunting = false;
        walk.paused = true;
        walk.changed = now;
    }
    // Auto Play has its own way to let the player walk, and its attacks look like clicks here.
    if (AutoWalk::ManualMove() && !playing && now - walk.changed > 500)
    {
        resume = false;
        return StopWalk("Auto pathing stopped");
    }
    const bool gone = !Refresh(quest);
    if (gone && !walk.hunting) return StopWalk();
    if (!received && !walk.hunting) { AutoWalk::Stop(); return; }
    if (playing && !walk.hunting)
    {
        if (!target.hunt) return StopWalk("Auto Play is running");
        walk.hunting = true;
        walk.paused = false;
        updated = 0;
    }
    if (walk.paused && target.hunt && target.firstGate < 0 && !AutoPlay::Unavailable())
    {
        walk.paused = false;
        AutoPlay::Begin();
        return;
    }
    if (walk.hunting)
    {
        if (AutoPlay::Busy())
        {
            AutoWalk::Stop(!AutoPlay::ManualWalk());
            walk.busy = now;
            walk.failures = 0;
            walk.arrived = 0;
            walk.planning = false;
            return;
        }
        // Give the next target or the loot a moment. After the last kill all the loot comes first.
        const bool waiting = !gone && !received && (attempts < 3 || now - requested < 5000);
        const bool lost = gone || (!waiting && !(received && target.hunt && target.arrow));
        if (walk.busy && now - walk.busy < DWORD(lost ? 2500 : 400)) return;
        if (waiting) { AutoWalk::Stop(); return; }
        if (lost)
        {
            // Not only for a moment, as during a change of the map.
            if (!walk.lost) walk.lost = now;
            if (now - walk.lost >= 2500) Advance();
            return;
        }
        walk.lost = 0;
        if (walk.chained && target.firstGate >= 0)
        {
            walk.distant.push_back(quest);
            return Advance();
        }
        if (walk.excluded && now - walk.excluded > 60 * 1000)
        {
            walk.portals.clear();
            walk.monsters.clear();
            walk.excluded = 0;
        }
    }
    if (!target.arrow) return StopWalk(walk.failures ? "No walkable way found" : "");

    const auto state = AutoWalk::Go(target.walk);
    walk.planning = state == AutoWalk::State::Planning;
    if (state == AutoWalk::State::Blocked)
    {
        if (Exclude()) return;
        if (walk.hunting) Advance();
        else StopWalk("No walkable way found");
        return;
    }
    if (state != AutoWalk::State::Arrived) { walk.arrived = 0; return; }
    // At a Warp Gate the player chooses the destination and the walk goes on after it.
    if (target.gate)
    {
        // The time of Auto Play does not run out while waiting.
        if (walk.hunting)
        {
            AutoPlay::Finish("Choose the destination at the Warp Gate");
            walk.hunting = false;
            walk.paused = true;
            walk.changed = now;
        }
        return;
    }
    if (!walk.arrived) walk.arrived = now;
    if (walk.hunting)
    {
        walk.failures = 0;
        if (target.spawn >= 0) visited[target.spawn] = now;
        else if (unitID && now - walk.arrived > 5000)
        {
            // Auto Play does not attack this one.
            walk.monsters.push_back(unitID);
            walk.excluded = now;
            walk.arrived = 0;
            updated = 0;
        }
        return;
    }
    // At a spawn point the monsters may take a moment to appear.
    if (target.spawn < 0) StopWalk("You have arrived");
    else if (now - walk.arrived > 3000) StopWalk("No monsters here yet");
}

bool OnMouseClick()
{
    if (!ButtonShown() || !HudPanel::Hover(WalkButton())) return false;
    if (walk.active)
    {
        resume = false;
        StopWalk("Auto pathing stopped");
    }
    else StartWalk();
    return true;
}

void Render(int id)
{
    if (!Refresh(id) || custom.active) return;
    auto* goal = CQUESTGAME->GetQuestInstance()->GetQuest(id);
    const int x = RESOLUTION_WIDTH / 2, y = RESOLUTION_HEIGHT / 5;
    std::string label = target.name, note = target.note;
    if (!received)
    {
        label = goal->GetName();
        note = attempts >= 3 && TICKCOUNT - requested > 5000 ? "The navigator is unavailable" : "Finding the way...";
    }
    else if (target.arrow)
    {
        DrawArrowAt(x, y, target);
        const int metres = int((Distance(Player(), target.waypoint) + target.beyond) / UnitsPerMetre);
        if (target.search) note = FormatString("None in sight. Next spawn area: %dm", metres);
        else label = FormatString("%s  -  %dm", target.name.c_str(), metres);
    }
    HudPanel::Serif({x - 300, y + ArrowHeight + 4, 600, 24}, label.c_str(), labelColor, 17, DT_CENTER);
    const auto line = [&](int top, const std::string& text)
    {
        if (text.empty()) return;
        HudPanel::Caption({x - 299, top + 1, 600, 18}, text.c_str(), 0xE0000000, DT_CENTER);
        HudPanel::Caption({x - 300, top, 600, 18}, text.c_str(), HudPanel::pale, DT_CENTER);
    };
    line(y + ArrowHeight + 26, note);
    if (ButtonShown()) HudPanel::Chip(WalkButton(), walk.active ? "Stop pathing" : "Auto pathing", walk.active);
    if (walk.active && walk.planning) line(y + ArrowHeight + 73, "Finding the way...");
    else if (walk.told && TICKCOUNT - walk.told < 5000) line(y + ArrowHeight + 73, walk.message);
}
}
