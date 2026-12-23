#include "stdafx.h"
#include "AutoPlay.h"
#include "../../shared/PartyFinder.h"
#include "AutoPlayRules.h"
#include "AutoPlayAllowance.h"
#include <cmath>
#include <map>
#include <set>
#include <vector>

extern DropItemView saItemsStage[1024];
BOOL __cdecl OpenPlaySkill(Skill* skill);
void CloseDropItemView(DropItemView* item);

namespace AutoPlay
{
namespace
{
using namespace AutoPlayRules;

// Use the same trace, potion animation and availability checks as normal play.
// The engine owns movement, hit timing, inventory changes and network requests.
namespace Engine
{
    auto const BeginTrace = reinterpret_cast<BOOL(__cdecl*)()>(0x00452920);
    auto const BeginPotion = reinterpret_cast<BOOL(__cdecl*)()>(0x004594E0);
    auto const Available = reinterpret_cast<BOOL(__cdecl*)(Skill*)>(0x00520A00);
    DropItemView*& PendingDrop() { return *reinterpret_cast<DropItemView**>(0x00CF48A8); }
    ItemData*& Potion() { return *reinterpret_cast<ItemData**>(0x035EB670); }
    DWORD WorldTime() { return READDWORD(0x00CF4750); }

    void Trace(UnitData* monster, DropItemView* drop)
    {
        CHARACTERGAME->CancelAttack();
        auto oldUnit = UNITDATA_HOVER;
        auto oldItem = ITEMVIEW_SELECTED;
        UNITDATA_HOVER = monster;
        ITEMVIEW_SELECTED = drop;
        SELECTED_MOUSE_BUTTON = monster ? 2 : 1;
        BeginTrace();
        UNITDATA_HOVER = oldUnit;
        ITEMVIEW_SELECTED = oldItem;
    }
}

enum Role { Single, Area };
struct AreaSkill
{
    ESkillID id;
    ESkillArrayPointer radius;
    bool self;
};

// Only expose repeatable attack skills. Several classes have passive, ground
// or party skills which cannot be driven by a normal targeted attack.
const AreaSkill areas[] = {
    { SKILLID_Tornado, Pikeman_Tornado_Range, true },
    { SKILLID_CycloneStrike, Fighter_CycloneStrike_Range, true },
    { SKILLID_MechanicBomb, Mech_MechanicBomb_Area, false },
    { SKILLID_Spark, Mech_Spark_Area, false },
    { SKILLID_ArrowofRage, Archer_ArrowofRage_Area, false },
    { SKILLID_BombShot, Archer_BombShot_Area, false },
    { SKILLID_LightningJavelin, Atalanta_LightningJavelin_Radius_New, false },
    { SKILLID_Brandish, Knight_Brandish_Area, true },
    { SKILLID_FireBall, Magician_FireBall_Area, false },
    { SKILLID_Watornado, Magician_Watornado_Area, false },
    { SKILLID_Diastrophism, Magician_Diastrophism_Area, true },
    { SKILLID_DivineLightning, Priestess_DivineLightning_ATKRadius_New, true },
    { SKILLID_GustSlash, Assassin_GustSlash_Area, false },
    { SKILLID_SpiritualFlare, Shaman_SpiritualFlare_Range, false }
};
const ESkillID singles[] = {
    SKILLID_PreciseHit, SKILLID_JumpingCrash, SKILLID_Expansion, SKILLID_ChainLance, SKILLID_ShadowMaster,
    SKILLID_DoubleImpact, SKILLID_TripleImpact, SKILLID_BrutalSwing, SKILLID_AvengingCrash, SKILLID_Destroyer,
    SKILLID_GreatSmash, SKILLID_GrandSmash, SKILLID_WindArrow, SKILLID_PerfectAim, SKILLID_Avalanche,
    SKILLID_Farina, SKILLID_BiggerSpear, SKILLID_FireJavelin, SKILLID_SplitJavelin, SKILLID_Vengeance,
    SKILLID_DoubleCrash, SKILLID_GrandCross, SKILLID_DivinePiercing, SKILLID_FireBolt, SKILLID_DeathRay,
    SKILLID_HolyBolt, SKILLID_MultiSpark, SKILLID_VigorBall, SKILLID_Stinger, SKILLID_RunningHit,
    SKILLID_SoreBlade, SKILLID_DarkBolt, SKILLID_Scratch, SKILLID_Judgement
};
const ESkillID buffs[] = {
    SKILLID_Vague, SKILLID_ConcentrationSA, SKILLID_PhysicalAbsorb, SKILLID_Maximize,
    SKILLID_ForceofNature, SKILLID_Windy, SKILLID_HolyBody, SKILLID_DrasticSpirit,
    SKILLID_EnergyShield, SKILLID_HolyReflection, SKILLID_Inpes, SKILLID_AdventMigal
};
const int MaxBuffSlots = _countof(buffs);

const AreaSkill* AreaInfo(DWORD id)
{
    for (const auto& area : areas)
        if (area.id == id) return &area;
    return nullptr;
}

bool Eligible(const Skill& skill, Role role)
{
    if (skill.iLevel < 1 || skill.iLevel > 10 || SKILLDATAHANDLER->IsSkillLocked(skill.iID))
        return false;
    if (role == Area) return AreaInfo(skill.iID) != nullptr;
    if (role == Single)
    {
        for (auto id : singles) if (skill.iID == id) return true;
    }
    return false;
}

bool EligibleBuff(const Skill& skill)
{
    if (skill.iLevel < 1 || skill.iLevel > 10 || SKILLDATAHANDLER->IsSkillLocked(skill.iID)) return false;
    for (auto id : buffs) if (skill.iID == id) return true;
    return false;
}

const EItemType potionTypes[] = { ITEMTYPE_HealthPotion, ITEMTYPE_ManaPotion, ITEMTYPE_StaminaPotion };
const int PotionKinds = _countof(potionTypes), PotionTiers = 5;
const int AllPotions = (1 << (PotionKinds * PotionTiers)) - 1;
const int MaxLimit = 9999;

int PotionKind(EItemType type)
{
    for (int kind = 0; kind < PotionKinds; ++kind)
        if (potionTypes[kind] == type) return kind;
    return -1;
}

int PotionBit(int kind, int tier) { return 1 << (kind * PotionTiers + tier); }

struct Settings
{
    int radius = 500, threshold = 3, hp = 60, mp = 30, sp = 20;
    int gold = 1, items = 0, bosses = 0;
    int autoAccept = 0, autoInvite = 0;
    int potionMask = 0, limits[PotionKinds] = {}; // Zero limit means unlimited.
    int skills[2] = { -1, -1 }; // -1 selects the first learned attack skill.
    int buffSkills[MaxBuffSlots] = {};
    char section[80] = {};

    void Profile(bool write)
    {
        INI::CReader ini("game.ini");
        auto field = [&](const char* name, int& value, int low, int high)
        {
            if (write) ini.WriteInt(section, name, value);
            else
            {
                int saved = ini.ReadInt(section, name, value);
                if (saved >= low && saved <= high) value = saved;
            }
        };
        field("Radius", radius, 100, 1200);
        field("MinimumHits", threshold, 2, 10);
        field("Health", hp, 0, 95);
        field("Mana", mp, 0, 95);
        field("Stamina", sp, 0, 95);
        field("Gold", gold, 0, 1);
        field("Items", items, 0, 1);
        // Older profiles collected potions with the general item switch.
        if (!write) potionMask = items ? AllPotions : 0;
        field("PotionLoot", potionMask, 0, AllPotions);
        field("HealthLimit", limits[0], 0, MaxLimit);
        field("ManaLimit", limits[1], 0, MaxLimit);
        field("StaminaLimit", limits[2], 0, MaxLimit);
        field("Bosses", bosses, 0, 1);
        field("AutoAcceptParty", autoAccept, 0, 1);
        field("AutoInviteParty", autoInvite, 0, 1);
        field("Single", skills[Single], -1, INT_MAX);
        field("Area", skills[Area], -1, INT_MAX);
        if (write)
        {
            ini.WriteInt(section, "BuffSlots", MaxBuffSlots);
            for (int i = 0; i < MaxBuffSlots; ++i)
                field(FormatString("Buff%d", i + 1), buffSkills[i], 0, INT_MAX);
        }
        else if (ini.ReadInt(section, "BuffSlots", -1) < 0)
            buffSkills[0] = ini.ReadInt(section, "Buff", 0);
        else
            for (int i = 0; i < MaxBuffSlots; ++i)
                field(FormatString("Buff%d", i + 1), buffSkills[i], 0, INT_MAX);
    }

    Skill* Selected(Role role) const
    {
        for (auto& skill : USESKILLS.saUseSkill)
            if ((skills[role] == -1 || skills[role] == skill.iID) && Eligible(skill, role))
                return &skill;
        return nullptr;
    }

    Skill* SelectedBuff(int slot) const
    {
        if (slot < 0 || slot >= MaxBuffSlots || !buffSkills[slot]) return nullptr;
        for (auto& skill : USESKILLS.saUseSkill)
            if (skill.iID == buffSkills[slot] && EligibleBuff(skill)) return &skill;
        return nullptr;
    }

    int BuffPosition(int id) const
    {
        for (int i = 0; i < MaxBuffSlots; ++i) if (buffSkills[i] == id) return i;
        return -1;
    }

    void Cycle(Role role, int step)
    {
        int choices[22] = { 0, -1 };
        int count = 2, index = skills[role] == -1 ? 1 : 0;
        for (auto& skill : USESKILLS.saUseSkill)
        {
            if (!Eligible(skill, role)) continue;
            if (skill.iID == skills[role]) index = count;
            choices[count++] = skill.iID;
        }
        skills[role] = choices[(index + step + count) % count];
    }

    void ToggleBuff(int id)
    {
        int position = BuffPosition(id);
        if (position >= 0)
        {
            for (int i = position; i + 1 < MaxBuffSlots; ++i) buffSkills[i] = buffSkills[i + 1];
            buffSkills[MaxBuffSlots - 1] = 0;
            return;
        }
        for (int i = 0; i < MaxBuffSlots; ++i)
            if (!buffSkills[i]) { buffSkills[i] = id; return; }
    }

    void MoveBuff(int id, int direction)
    {
        int position = BuffPosition(id);
        if (position < 0) return;
        int next = position + direction;
        if (next < 0 || next >= MaxBuffSlots || !buffSkills[next]) return;
        std::swap(buffSkills[position], buffSkills[next]);
    }
} config;

struct Session
{
    bool running = false, returning = false, manualWalk = false;
    int map = -1, player = 0, target = 0, skipped = 0;
    DWORD started = 0, lastTick = 0, lastPotion = 0, lastBuff = 0, skipTime = 0, cleanup = 0;
    DWORD lastBuffAttempt[MaxBuffSlots] = {};
    Point3D origin;
    Progress progress;
    Skill* skill = nullptr;
    int drop = -1, dropID = 0;
    Point3D dropPosition;
    DWORD retry[1024] = {};
    std::map<int, int> requiredWeight;
    std::map<int, unsigned> rejectedLayout;
    DWORD pausedMs = 0, ended = 0, lastPartyScan = 0, lastInvite = 0;
    std::set<int> invited;
    INT64 initialExp = 0, exp = 0;
    int coins = 0;
    int initialGold = 0;
} session;

std::map<DWORD, UI::Image*> skillIcons;
UI::Image* potionIcons[PotionKinds][PotionTiers] = {};
struct FinderState
{
    bool open = false, received = false;
    int target = 0;
    DWORD lastQuery = 0, opened = 0, sent = 0;
    PartyFinder::Result data;
};
FinderState finder;
UI::Image* groupIcon = nullptr;
UI::Image* portraits[11] = {};
void QueryFinder(int action, int page);
bool panel = false;
int panelX = -1, panelY = -1;
bool dragging = false;
int dragOffsetX = 0, dragOffsetY = 0;
int tab = 0, profileID = 0;
const char* status = "Ready";
UI::Image* swordsIcon = nullptr;
UI::Image* runIcon = nullptr;
bool badgeLoadAttempted = false;
using TimePacket = AutoPlayTimePacket;
Allowance allowance;
unsigned serial = 0;

void RequestTime(int mode)
{
    auto packet = allowance.Request(mode, TICKCOUNT, ++serial);
    if (SOCKETG && SOCKETG->bConnected)
        SENDPACKETG(reinterpret_cast<Packet*>(&packet), TRUE);
}

const char* TimeLabel()
{
    const int left = allowance.Remaining(TICKCOUNT);
    if (left == TimePacket::Unlimited) return "Unlimited";
    if (left == TimePacket::Busy) return "In use";
    if (left < 0) return allowance.pending ? "Checking" : "Offline";
    if (!left) return "Reset 00:00";
    const int seconds = (left + 999) / 1000;
    return FormatString("%02d:%02d", seconds / 60, seconds % 60);
}

bool InWorld()
{
    return Game::GetGameMode() == GAMEMODE_InGame && UNITDATA && UNITDATA->iID &&
        UNITDATA->psModelAnimation && UNITDATA->iLoadedMapIndex >= 0 &&
        UNITDATA->iLoadedMapIndex < 2 && FIELDGAME[UNITDATA->iLoadedMapIndex];
}

const char* BlockReason()
{
    if (!InWorld() || !SOCKETG || !SOCKETG->bConnected || DISCONNECT_TIME)
        return "Waiting for the game connection";
    if (CHARACTERGAME->GetCurrentHP() <= 0 || UNITDATA->psModelAnimation->iType == ANIMATIONTYPE_Die)
        return "Revive before starting a hunt";
    const int map = MAP_ID;
    if (map < 0 || map >= NUM_MAPS || map == MAPID_Bellatra || map == MAPID_BlessCastle ||
        map == MAPID_QuestArena || map == MAPID_T5QuestArena || map == MAPID_BattleTown ||
        map == MAPID_GhostCastle || (map == (int)READDWORD(0x03A975F8) && READDWORD(0x03A975F4) > TICKCOUNT))
        return "Auto Play is unavailable in this area";
    switch (FIELDGAME[UNITDATA->iLoadedMapIndex]->iMapType)
    {
        case MAPTYPE_Forest: case MAPTYPE_Desert: case MAPTYPE_Wasteland:
        case MAPTYPE_Dungeon: case MAPTYPE_Iron: case MAPTYPE_Ice: break;
        case MAPTYPE_Town: return "Leave town to start hunting";
        default: return "Move to a PvE hunting area";
    }
    return nullptr;
}

// Slots refer to the same stacks in INVENTORYITEMS. Count the two bag
// pages once, without adding the belt a second time or touching the cursor.
struct PotionStock
{
    int count[PotionKinds] = {};

    PotionStock()
    {
        for (auto page : { INVENTORYITEMS, TEMPINVENTORYITEMS })
            for (int i = 0; i < INVENTORY_DATACOUNT; ++i)
            {
                auto& item = page[i];
                if (!item.bValid || item.sItem.iPotionCount <= 0) continue;
                int kind = PotionKind(item.sItem.sItemID.ToItemType());
                if (kind >= 0) count[kind] += item.sItem.iPotionCount;
            }
    }

    bool Wanted(ItemID id) const
    {
        if (id.ToItemID() == ITEMID_Gold) return config.gold != 0;
        int kind = PotionKind(id.ToItemType());
        if (kind < 0) return config.items != 0;
        int tier = ((id.ToInt() >> 8) & 0xFF) - 1;
        return tier >= 0 && tier < PotionTiers && (config.potionMask & PotionBit(kind, tier)) &&
            (!config.limits[kind] || count[kind] < config.limits[kind]);
    }
};

ItemData* FindPotion(EItemType type)
{
    auto usable = [type](ItemData& item)
    {
        return item.bValid && item.sItem.iPotionCount > 0 && item.sItem.sItemID.ToItemType() == type;
    };
    for (int slot = ITEMSLOT_PotionOne - 1; slot <= ITEMSLOT_PotionThree - 1; ++slot)
    {
        int index = INVENTORYITEMSLOT[slot].iItemIndex;
        if (index > 0 && index <= INVENTORY_DATACOUNT && usable(INVENTORYITEMS[index - 1]))
            return &INVENTORYITEMS[index - 1];
    }
    for (auto page : { INVENTORYITEMS, TEMPINVENTORYITEMS })
        for (int i = 0; i < INVENTORY_DATACOUNT; ++i)
            if (usable(page[i])) return &page[i];
    return nullptr;
}

void Release()
{
    CHARACTERGAME->CancelAttack();
    AUTOATTACKMODE = FALSE;
    UNITDATA->bWalking = FALSE;
    session.skill = nullptr;
    session.target = 0;
    session.drop = -1;
    session.returning = false;
}

void Stop(const char* reason)
{
    if (!session.running) return;
    if (allowance.mode == TimePacket::Hunt) RequestTime(TimePacket::Pause);
    if (!session.manualWalk) session.ended = TICKCOUNT;
    if (InWorld() && UNITDATA->iID == session.player)
    {
        session.exp = CHARACTERGAME->GetEXP() - session.initialExp;
        session.coins = UNITDATA->sCharacterData.iGold - session.initialGold;
        if (!session.manualWalk) Release();
    }
    session.manualWalk = false;
    session.running = false;
    status = reason;
}

void Start()
{
    if (BlockReason()) { panel = true; return; }
    if (allowance.Remaining(TICKCOUNT) == 0 && !allowance.RefreshIdle(TICKCOUNT))
    {
        panel = true;
        return;
    }
    session = Session{};
    session.running = true;
    RequestTime(TimePacket::Hunt);
    session.player = UNITDATA->iID;
    session.origin = UNITDATA->sPosition;
    session.map = MAP_ID;
    session.started = TICKCOUNT;
    session.initialExp = CHARACTERGAME->GetEXP();
    session.initialGold = UNITDATA->sCharacterData.iGold;
    Release();
    status = "Searching";
    panel = false;
}

bool PartyHasRoom()
{
    const auto party = PARTYHANDLER->GetPartyData();
    return !party.iMembersCount || (party.iMembersCount < MAX_PARTY_MEMBERS &&
        party.saMembers[0].sData.iID == session.player);
}

void InviteNearbyPlayer(DWORD now)
{
    // The normal party prompt lasts ten seconds. Leave time for a reply
    // and never send the same player a second invitation during this hunt.
    if (!config.autoInvite || now - session.lastPartyScan < 2000 ||
        (session.lastInvite && now - session.lastInvite < 12000) || MESSAGEBOX->IsOpen())
        return;
    session.lastPartyScan = now;
    if (!PartyHasRoom()) return;

    int nearest = INT_MAX, candidate = 0;
    for (int i = 0; i < MAX_UNITS; ++i)
    {
        auto& unit = UNITGAME->pcaUnitData[i];
        if (!unit.bActive || !unit.iID || unit.iID == session.player || !unit.IsPlayer() ||
            !unit.psModelAnimation || unit.IsDead() || unit.iLoadedMapIndex != UNITDATA->iLoadedMapIndex ||
            unit.sCharacterData.iLevel < 1 || abs(unit.sCharacterData.iLevel - UNITDATA->sCharacterData.iLevel) > 10 ||
            PARTYHANDLER->IsPartyMember(unit.iID) || PARTYHANDLER->IsRaidMember(unit.iID) ||
            session.invited.count(unit.iID))
            continue;
        const int distance = DistanceSquared(unit.sPosition, UNITDATA->sPosition);
        if (distance < nearest && distance <= config.radius * config.radius &&
            DistanceSquared(unit.sPosition, session.origin) <= config.radius * config.radius)
        {
            nearest = distance;
            candidate = unit.iID;
        }
    }
    if (candidate)
    {
        session.invited.insert(candidate);
        session.lastInvite = now;
        PacketRequestParty request{};
        request.iTargetID = candidate;
        request.eState = PARTYSTATE_None;
        PARTYHANDLER->ProcessPacket(&request);
    }
}

bool InHuntRange(const Point3D& position)
{
    return DistanceSquared(position, session.origin) <= config.radius * config.radius &&
        DistanceSquared(position, UNITDATA->sPosition) != INT_MAX;
}

bool Monster(UnitData& unit)
{
    if (!unit.bActive || !unit.iID || unit.iID == session.player || !unit.IsNonPlayerMonster() || !unit.psModelAnimation ||
        unit.psModelAnimation->iType == ANIMATIONTYPE_Die || unit.GetCurrentHealth() <= 0 ||
        (unit.sCharacterData.iClanID && unit.sCharacterData.iClanID == UNITDATA->sCharacterData.iClanID) ||
        (!config.bosses && (unit.sCharacterData.bExclusiveBoss || unit.sCharacterData.sMonsterClass == EMonsterClass::Boss)))
        return false;
    return InHuntRange(unit.sPosition);
}

// Snapshot only for this decision. Quest progress and party membership can
// change between swings, and the quest system owns the lifetime of each entry.
struct KillObjective
{
    QuestData* quest;
    int monster;
};

std::vector<KillObjective> KillObjectives()
{
    std::vector<KillObjective> result;
    if (!CQUESTGAME || !CQUESTGAME->GetQuestInstance()) return result;

    const auto& party = PARTYHANDLER->GetPartyData();
    for (auto* quest : CQUESTGAME->GetQuestInstance()->GetData())
    {
        if (!quest || quest->IsFinished() || (quest->IsTimeQuest() && !quest->GetTimeQuest())) continue;

        // Tier 3 weapon kills are tracked separately from the normal kill counters.
        if (quest->HasOtherRequirements() && !quest->IsOtherRequirementsFinished())
        {
            const int slot = INVENTORYITEMSLOT[ITEMSLOT_RightHand - 1].iItemIndex;
            if (slot > 0 && slot <= INVENTORY_DATACOUNT)
            {
                const auto& equipped = INVENTORYITEMS[slot - 1];
                const auto& weapon = equipped.sItem;
                if (equipped.bValid && weapon.eCraftType == ITEMCRAFTTYPE_QuestWeapon &&
                    weapon.sMatureBar.sCur > 0 && weapon.uQuestMonId && weapon.uQuestMonId != QUEST_MONSTERID_ANY)
                    result.push_back({nullptr, int(weapon.uQuestMonId)});
            }
        }

        if (quest->IsKillsFinished()) continue;
        if (party.iRaidCount > 0 ? !quest->QuestAllowsRaid() :
            party.iMembersCount > 0 ? !quest->QuestAllowsParty() : !quest->QuestAllowsSolo()) continue;
        for (int i = 0; i < QUEST_MONSTERITEM_MAX; ++i)
            if (quest->GetMonsterKilledAmount(i) < quest->GetMonstersReq(i))
                result.push_back({quest, quest->GetMonsterID(i)});
    }
    return result;
}

int QuestPriority(const std::vector<KillObjective>& objectives, UnitData& unit)
{
    const int monster = unit.sCharacterData.iUniqueMonsterID;
    if (monster == VAMPBEE_MONSTER_ID) return 0;
    int priority = 0;
    for (const auto& goal : objectives)
    {
        if (goal.monster && goal.monster != monster) continue;
        if (goal.quest && !goal.quest->IsInArea(session.map, unit.sPosition.iX, unit.sPosition.iZ)) continue;
        if (goal.monster) return 2;
        priority = 1;
    }
    return priority;
}

UnitData* Target(DWORD now)
{
    const auto objectives = KillObjectives();
    UnitData* best = nullptr;
    int bestPriority = -1;
    int nearest = INT_MAX;
    for (int i = 0; i < MAX_UNITS; ++i)
    {
        auto& unit = UNITGAME->pcaUnitData[i];
        if (!Monster(unit) || (unit.iID == session.skipped && now - session.skipTime < 15000)) continue;
        const bool current = unit.iID == session.target;
        if (current && objectives.empty()) return &unit;
        const int priority = QuestPriority(objectives, unit);
        // Hold the current target unless a higher priority monster appears.
        const int distance = current ? -1 : DistanceSquared(UNITDATA->sPosition, unit.sPosition);
        if (priority > bestPriority || (priority == bestPriority && distance < nearest))
        {
            bestPriority = priority;
            nearest = distance;
            best = &unit;
        }
    }
    return best;
}

int CountHits(Skill& skill, UnitData& target)
{
    const auto& area = *AreaInfo(skill.iID);
    int range = SKILLMANAGERHANDLER->GetSkillIntValue(area.radius, skill.iLevel - 1);
    if (skill.iID == SKILLID_Tornado)
        range = SKILLMANAGERHANDLER->GetSkillRange(&skill) >> 8;
    if (range <= 0 || range > 4096) return 0;
    const auto& center = area.self ? UNITDATA->sPosition : target.sPosition;
    if (DistanceSquared(center, target.sPosition) > range * range) return 0;
    int count = 0;
    for (int i = 0; i < MAX_UNITS; ++i)
    {
        auto& unit = UNITGAME->pcaUnitData[i];
        if (Monster(unit) && DistanceSquared(center, unit.sPosition) <= range * range)
            if (++count >= config.threshold) break;
    }
    return count;
}

bool Ready(Skill* skill)
{
    if (!skill || !skill->UseSkillFlag) return false;
    const auto& info = skill->sSkillInfo;
    int level = skill->iLevel - 1;
    if (info.dwUseManaPointer && CHARACTERGAME->GetCurrentMP() < ((int*)info.dwUseManaPointer)[level])
        return false;
    if (CHARACTERGAME->GetCurrentSP() < info.iaSkillUseStamina[0] + level * info.iaSkillUseStamina[1])
        return false;
    return SKILLMANAGERHANDLER->CanUseSkill(skill) && Engine::Available(skill);
}

void AttackTarget(UnitData& target, DWORD now)
{
    int distance = DistanceSquared(target.sPosition, UNITDATA->sPosition);
    if (target.iID != session.target)
    {
        Release();
        session.target = target.iID;
        session.progress.Reset(now, distance, target.GetCurrentHealth());
    }
    else if (session.progress.Stalled(now, distance, target.GetCurrentHealth(), 9000))
    {
        session.skipped = target.iID;
        session.skipTime = now;
        Release();
        status = "Skipping blocked target";
        return;
    }

    Skill* area = config.Selected(Area);
    Skill* single = config.Selected(Single);
    int count = area ? CountHits(*area, target) : 0;
    bool useArea = count >= config.threshold && Ready(area);
    switch (ChooseAttack(count, config.threshold, useArea, !useArea && Ready(single)))
    {
        case Attack::Area: session.skill = area; status = "Area attack"; break;
        case Attack::Single: session.skill = single; status = "Single target"; break;
        default: session.skill = nullptr; status = "Basic attack"; break;
    }
    // Opening a window can interrupt the native trace without clearing focus.
    if (UNITDATA_FOCUSED != &target || !FOLLOWMODE_ACTION || !CANATTACK)
        Engine::Trace(&target, nullptr);
    SELECTED_MOUSE_BUTTON = session.skill ? 2 : 0;
    AUTOATTACKMODE = TRUE;
}

bool Drink(DWORD now)
{
    if (UNITDATA->psModelAnimation->iType == ANIMATIONTYPE_Potion ||
        UNITDATA->eNextMotionCode == ANIMATIONTYPE_Potion) return true;
    if (session.lastPotion && now - session.lastPotion < 1100) return false;

    ItemData* potion = nullptr;
    if (NeedsPotion(CHARACTERGAME->GetCurrentHP(), UNITDATA->GetMaxHealth(), config.hp))
        potion = FindPotion(ITEMTYPE_HealthPotion);
    if (!potion && NeedsPotion(CHARACTERGAME->GetCurrentMP(), UNITDATA->GetMaxMana(), config.mp))
        potion = FindPotion(ITEMTYPE_ManaPotion);
    if (!potion && NeedsPotion(CHARACTERGAME->GetCurrentSP(), UNITDATA->GetMaxStamina(), config.sp))
        potion = FindPotion(ITEMTYPE_StaminaPotion);
    if (!potion || !Engine::BeginPotion()) return false;

    Engine::Potion() = potion;
    session.lastPotion = now;
    status = "Using potion";
    return true;
}

bool Rebuff(DWORD now)
{
    if (session.lastBuff && now - session.lastBuff < 1500) return false;
    for (int slot = 0; slot < MaxBuffSlots; ++slot)
    {
        Skill* buff = config.SelectedBuff(slot);
        if (!buff || SKILLMANAGERHANDLER->IsActiveBuff(buff->iID) ||
            (session.lastBuffAttempt[slot] && now - session.lastBuffAttempt[slot] < 8000) || !Ready(buff))
            continue;
        Release();
        session.lastBuff = now;
        session.lastBuffAttempt[slot] = now;
        auto hover = UNITDATA_HOVER;
        auto right = USESKILLS.pRightSkill;
        SELECTED_MOUSE_BUTTON = 2;
        UNITDATA_HOVER = nullptr;
        USESKILLS.pRightSkill = buff;
        OpenPlaySkill(buff);
        USESKILLS.pRightSkill = right;
        UNITDATA_HOVER = hover;
        SELECTED_MOUSE_BUTTON = 0;
        status = FormatString("Casting %s", buff->szName);
        return true;
    }
    return false;
}

bool ValidDrop(DropItemView& item)
{
    if (!item.bActive || item.bHidden || !item.iItemID.ToInt() ||
        Engine::WorldTime() - item.dwLastUpdate > ITEM_TRANS_LIMIT_TIME) return false;
    return InHuntRange(item.sPosition);
}

bool SameDrop()
{
    auto& item = saItemsStage[session.drop];
    return ValidDrop(item) && item.iItemID.ToInt() == session.dropID &&
        (PotionKind(item.iItemID.ToItemType()) < 0 || PotionStock().Wanted(item.iItemID)) &&
        item.sPosition.iX == session.dropPosition.iX && item.sPosition.iZ == session.dropPosition.iZ;
}

bool InventoryBusy()
{
    return ITEMHANDLER->GetMouseItem()->bValid || WINDOW_ISOPEN_TRADE || WINDOW_ISOPEN_WAREHOUSE ||
        WINDOW_ISOPEN_NPC_SHOP || WINDOW_ISOPEN_PERSONALSHOP_ME || WINDOW_ISOPEN_PERSONALSHOP_OTHERS ||
        WINDOW_ISOPEN_MIXING || WINDOW_ISOPEN_CRAFTING || WINDOW_ISOPEN_AGING || WINDOW_ISOPEN_SMELTING ||
        SHOWSPECIAL_ITEM || NOTCHANGE_ITEM || AGEPACKET_SENDING || PERSONALSHOP_SENDING;
}

// DropItemView has no stack quantity or rolled weight. Remember late placement
// failures until the bag layout changes, even if the server respawns the drop.
struct LootCapacity
{
    int remaining = UNITDATA->sCharacterData.sWeight.sMax - UNITDATA->sCharacterData.sWeight.sCur;
    unsigned layout = 2166136261u;
    bool room = false;

    LootCapacity()
    {
        int occupied[2] = {};
        for (int page = 0; page < 2; ++page)
        {
            for (int i = 0; i < INVENTORY_DATACOUNT; ++i)
            {
                auto& item = page ? TEMPINVENTORYITEMS[i] : INVENTORYITEMS[i];
                if (!item.bValid || item.iItemSlot) continue;
                const int cells = ((item.iWidth + 21) / 22) * ((item.iHeight + 21) / 22);
                occupied[page] += cells;
                if (!page && item.sItem.sSpecialItemType[1] == 8) occupied[1] += cells;
                for (unsigned part : {unsigned(page), unsigned(item.sBaseItemID.ToInt()),
                                      unsigned(item.sPosition.iX), unsigned(item.sPosition.iY)})
                    layout = (layout ^ part) * 16777619u;
            }
        }
        room = occupied[0] < 12 * 6 || occupied[1] < 12 * 6;
    }

    bool Allows(ItemID id) const
    {
        if (id.ToItemID() == ITEMID_Gold) return true;
        if (!room || remaining <= 0) return false;
        const auto rejected = session.rejectedLayout.find(id.ToInt());
        if (rejected != session.rejectedLayout.end() && rejected->second == layout) return false;
        const auto weight = session.requiredWeight.find(id.ToInt());
        if (weight != session.requiredWeight.end() && weight->second > remaining) return false;
        auto data = ITEMHANDLER->FindItemTableByCode(id.ToInt());
        if (!data || !CHARACTERGAME->CheckInventoryWeight(data)) return false;
        if (id.ToItemBase() == ITEMBASE_Potion)
        {
            for (int i = 0; i < INVENTORY_DATACOUNT; ++i)
            {
                auto& stack = INVENTORYITEMS[i];
                if (stack.bValid && !stack.iItemSlot && stack.sBaseItemID.ToInt() == id.ToInt())
                    return true;
            }
        }
        return CHARACTERGAME->CheckInventorySpace(data) || CanFitOtherPage(data);
    }
};

bool Loot(DWORD now)
{
    if ((!config.gold && !config.items && !config.potionMask) || InventoryBusy())
    {
        if (session.drop >= 0) Release();
        return false;
    }
    const LootCapacity capacity;
    if (session.drop >= 0)
    {
        int i = session.drop;
        int d = DistanceSquared(UNITDATA->sPosition, session.dropPosition);
        if (SameDrop() && capacity.Allows(saItemsStage[i].iItemID))
        {
            if (Engine::PendingDrop() == &saItemsStage[i] && !session.progress.Stalled(now, d, 0, 3000))
                return true;
            session.retry[i] = now;
        }
        Release();
        return false;
    }
    if ((!capacity.room || capacity.remaining <= 0) && !config.gold) return false;
    const PotionStock stock;
    std::set<int> blocked;
    int nearest = INT_MAX, index = -1;
    // These are the server-filtered world drops. Do not use bVisible, which
    // depends on camera angle and rendering and may be stale while minimized.
    for (int i = 0; i < 1024; ++i)
    {
        auto& item = saItemsStage[i];
        if (!ValidDrop(item) || !stock.Wanted(item.iItemID) || (session.retry[i] && now - session.retry[i] < 5000)) continue;
        int distance = DistanceSquared(UNITDATA->sPosition, item.sPosition);
        if (distance >= nearest) continue;
        const int code = item.iItemID.ToInt();
        if (item.iItemID.ToItemID() != ITEMID_Gold && (!capacity.room || capacity.remaining <= 0)) continue;
        if (blocked.count(code)) continue;
        if (!capacity.Allows(item.iItemID))
        {
            blocked.insert(code);
            continue;
        }
        nearest = distance;
        index = i;
    }
    if (index < 0) return false;
    Release();
    auto& item = saItemsStage[index];
    session.drop = index;
    session.dropID = item.iItemID.ToInt();
    session.dropPosition = item.sPosition;
    session.progress.Reset(now, nearest, 0);
    Engine::Trace(nullptr, &item);
    status = "Picking up loot";
    return true;
}

void ReturnHome(DWORD now, int distance)
{
    // A UI shortcut can cancel walking. Retry a stalled path without ending the hunt.
    if (!session.returning || session.progress.Stalled(now, distance, 0, 5000))
    {
        Release();
        session.returning = true;
        session.progress.Reset(now, distance, 0);
        status = "Returning to start";
        UNITDATA->SetTargetPosi(session.origin.iX >> 8, session.origin.iZ >> 8);
    }
}
} // namespace

bool Running() { return session.running; }

void ReceiveTime(const AutoPlayTimePacket& reply)
{
    if (!allowance.Receive(reply, TICKCOUNT)) return;
    if (session.running && !session.manualWalk && !allowance.granted)
        Stop(allowance.balance == 0 ? "Daily time used. Resets at 00:00 server time" :
             allowance.balance == TimePacket::Busy ? "Auto Play is active on another character" :
             "Unable to confirm Auto Play time");
}

void BeginManualWalk()
{
    if (!session.running || session.manualWalk || !InWorld() || UNITDATA->iID != session.player ||
        MOUSEHANDLER->IsNoMove() || UNITDATA_HOVER || ITEMVIEW_SELECTED || MESSAGEBOX->IsOpen())
        return;

    // Yield the native trace once, before the engine handles the ground click.
    Release();
    session.manualWalk = true;
    session.ended = TICKCOUNT;
    RequestTime(TimePacket::Pause);
    status = "Walking";
}

void EndManualWalk()
{
    if (!session.manualWalk) return;
    session.pausedMs += TICKCOUNT - session.ended;
    session.manualWalk = false;
    if (!InWorld() || UNITDATA->iID != session.player) return;
    if (const char* reason = BlockReason())
    {
        Stop(reason);
        return;
    }
    session.origin = UNITDATA->sPosition;
    session.map = MAP_ID;
    RequestTime(TimePacket::Hunt);
    session.lastTick = TICKCOUNT - 150;
    status = "Searching";
}

namespace
{
bool placingPickup = false;

// The normal E switch moves bag records, leaving equipment and the weapon
// switch slots in place. Work directly on the inactive grid so the player
// keeps their current page and all live item pointers stay valid.
struct BagSpace
{
    ItemData* slot = nullptr;
    Point2D position{};
    bool merge = false;
};

BagSpace OtherPageSpace(ItemData& incoming)
{
    BagSpace result;
    if (incoming.sItem.sSpecialItemType[1] == 8) return result;
    const bool potion = incoming.sBaseItemID.ToItemBase() == ITEMBASE_Potion;
    for (int i = 0; i < INVENTORY_DATACOUNT; ++i)
    {
        if (i >= INVENTORYSLOT_WHEEL && i < INVENTORYSLOT_WHEELCOUNT) continue;
        auto& other = TEMPINVENTORYITEMS[i];
        if (!other.bValid)
        {
            if (!result.slot) result.slot = &other;
        }
        else if (potion && !other.iItemSlot && other.sBaseItemID.ToInt() == incoming.sBaseItemID.ToInt())
        {
            result.slot = &other;
            result.merge = true;
            return result;
        }
    }
    const int cell = 22, width = 12 * cell, height = 6 * cell;
    if (!result.slot || incoming.iWidth <= 0 || incoming.iHeight <= 0 ||
        incoming.iWidth > width || incoming.iHeight > height) return {};

    // Same origin, column-first order and 12 by 6 grid as the native bag.
    const int left = READDWORD(0x035E5EF4), top = READDWORD(0x035E417C);
    for (int x = left; x + incoming.iWidth <= left + width; x += cell)
        for (int y = top; y + incoming.iHeight <= top + height; y += cell)
        {
            auto overlaps = [&](const ItemData& item)
            {
                return x < item.sPosition.iX + item.iWidth && x + incoming.iWidth > item.sPosition.iX &&
                       y < item.sPosition.iY + item.iHeight && y + incoming.iHeight > item.sPosition.iY;
            };
            bool fits = true;
            for (int i = 0; i < INVENTORY_DATACOUNT; ++i)
            {
                // Shared special items stay in the active array on both pages.
                auto& fixed = INVENTORYITEMS[i];
                auto& other = TEMPINVENTORYITEMS[i];
                if ((other.bValid && !other.iItemSlot && overlaps(other)) ||
                    (fixed.bValid && fixed.sItem.sSpecialItemType[1] == 8 && overlaps(fixed)))
                {
                    fits = false;
                    break;
                }
            }
            if (fits)
            {
                result.position = Point2D(x, y);
                return result;
            }
        }
    return {};
}
}

PickupScope::PickupScope(bool pickup) : previous(placingPickup), inventoryOpen(FALSE)
{
    placingPickup = pickup && allowance.Active(TICKCOUNT);
    if (placingPickup)
    {
        inventoryOpen = WINDOW_ISOPEN_INVENTORY;
        WINDOW_ISOPEN_INVENTORY = FALSE;
    }
}

PickupScope::~PickupScope()
{
    if (inventoryOpen) WINDOW_ISOPEN_INVENTORY = inventoryOpen;
    placingPickup = previous;
}

void ObservePickup(Item& item)
{
    if (!placingPickup || !session.running || item.sItemID.ToInt() != session.dropID ||
        item.sItemID.ToItemID() == ITEMID_Gold) return;
    const auto& weight = UNITDATA->sCharacterData.sWeight;
    const int needed = item.sItemID.ToItemBase() == ITEMBASE_Potion ? item.iPotionCount : item.iWeight;
    if (needed > weight.sMax - weight.sCur)
        session.requiredWeight[session.dropID] = needed;
}

bool CanFitOtherPage(ItemData* item)
{
    return allowance.Active(TICKCOUNT) && item && !InventoryBusy() && OtherPageSpace(*item).slot;
}

bool PlaceOnOtherPage(ItemData* item)
{
    if (!placingPickup || !item || !item->bValid || InventoryBusy()) return false;
    // A player may have switched pages or filled a gap while the reply was in flight.
    auto space = OtherPageSpace(*item);
    if (!space.slot)
    {
        if (session.running && item->sBaseItemID.ToInt() == session.dropID)
            session.rejectedLayout[session.dropID] = LootCapacity().layout;
        return false;
    }
    if (space.merge)
    {
        int count = item->sItem.iPotionCount;
        if (count <= 0 || space.slot->sItem.iPotionCount > INT_MAX - count) return false;
        space.slot->sItem.iPotionCount += count;
    }
    else
    {
        *space.slot = *item;
        space.slot->iItemSlot = 0;
        space.slot->sPosition = space.slot->sPlacePosition = space.position;
    }
    item->bValid = FALSE;
    ITEMHANDLER->ValidateInventoryItems();
    if (space.slot->sBaseItemID.ToItemBase() == ITEMBASE_Potion)
        CALLT(0x004AE430, 0x035EBB20); // ReFormPotionNum
    ITEMHANDLER->UpdateItemCharacterStatus();
    CHARACTERGAME->UpdateWeight();
    PLAYMINISOUND(space.slot->iInvItemSound);
    return true;
}

bool AutoAcceptParty()
{
    return session.running && !session.manualWalk && allowance.Active(TICKCOUNT) && config.autoAccept && !BlockReason() &&
        UNITDATA->iID == session.player && MAP_ID == session.map && PartyHasRoom() &&
        !SETTINGSHANDLER->GetModel()->GetSettings().bNoPartyRequest;
}

FrameSkill::FrameSkill()
{
    if (session.running && allowance.Active(TICKCOUNT) && session.skill && UNITDATA_FOCUSED && UNITDATA_FOCUSED->iID == session.target)
    {
        original = USESKILLS.pRightSkill;
        selected = session.skill;
        USESKILLS.pRightSkill = selected;
    }
}

FrameSkill::~FrameSkill()
{
    if (selected && USESKILLS.pRightSkill == selected)
        USESKILLS.pRightSkill = original;
}

void ReceiveFinder(const PartyFinder::Result& result)
{
    if (!finder.open || result.total < 0 || result.total > 100000 || result.page < 0 ||
        result.page > max(0, result.total-1) / PartyFinder::Rows) return;
    for (int i = 0; i < PartyFinder::Rows && result.page * PartyFinder::Rows + i < result.total; ++i)
    {
        const auto& row = result.rows[i];
        if (!row.id || row.job < 1 || row.job >= _countof(portraits) || row.name[31] ||
            row.members < 1 || row.members >= MAX_PARTY_MEMBERS) return;
    }
    finder.data = result;
    finder.received = true;
}

void LeaveWorld()
{
    Stop("Disconnected");
    allowance = Allowance{};
    finder = FinderState{};
    if (groupIcon) UI::ImageLoader::DeleteImage(groupIcon);
    groupIcon = nullptr;
    for (auto& portrait : portraits)
    {
        if (portrait) UI::ImageLoader::DeleteImage(portrait);
        portrait = nullptr;
    }
    if (swordsIcon) UI::ImageLoader::DeleteImage(swordsIcon);
    if (runIcon) UI::ImageLoader::DeleteImage(runIcon);
    swordsIcon = runIcon = nullptr;
    badgeLoadAttempted = false;
    for (auto& icon : skillIcons) UI::ImageLoader::DeleteImage(icon.second);
    skillIcons.clear();
    for (auto& row : potionIcons)
        for (auto& icon : row)
        {
            UI::ImageLoader::DeleteImage(icon);
            icon = nullptr;
        }
    panel = false;
    profileID = 0;
}

void Update()
{
    if (!InWorld() || profileID != UNITDATA->iID)
    {
        Stop("Character changed");
        finder = FinderState{};
        allowance = Allowance{};
        panel = false;
        profileID = 0;
        if (!InWorld() || !UNITDATA->GetName()[0]) return;
        session = Session{};
        config = Settings{};
        profileID = UNITDATA->iID;
        sprintf_s(config.section, "AutoPlay.%.31s", UNITDATA->GetName());
        config.Profile(false);
        status = "Ready";
    }
    if (finder.open && TICKCOUNT - finder.lastQuery >= 5000)
        QueryFinder(PartyFinder::Browse, finder.data.page);
    if (!session.running)
    {
        if (SOCKETG && SOCKETG->bConnected && allowance.RefreshIdle(TICKCOUNT))
            RequestTime(TimePacket::Query);
        return;
    }
    if (const char* reason = BlockReason())
    {
        Stop(reason);
        return;
    }
    if (session.manualWalk)
    {
        // A release outside the window may not deliver WM_LBUTTONUP.
        if (GetAsyncKeyState(VK_LBUTTON) & 0x8000)
        {
            if (allowance.RefreshIdle(TICKCOUNT)) RequestTime(TimePacket::Query);
            return;
        }
        EndManualWalk();
        if (!session.running) return;
    }
    if (session.map != MAP_ID)
    {
        Stop("Map changed. Start a new hunt here");
        return;
    }

    const DWORD clockNow = TICKCOUNT;
    if (!allowance.Active(clockNow))
    {
        if (!allowance.granted && allowance.pending && clockNow - allowance.sent < TimePacket::LeaseMs)
            return;
        Stop(allowance.Remaining(clockNow) == 0 ? "Daily time used. Resets at 00:00 server time" :
             "Auto Play time check timed out");
        return;
    }
    if (!allowance.pending && (clockNow - allowance.sent >= 5000 ||
        clockNow - allowance.sampled >= unsigned(allowance.reset)))
        RequestTime(TimePacket::Hunt);

    // Validate the engine's live pointers before every frame. Slots can be
    // recycled between decisions, including for a player or an NPC.
    if (session.target && UNITDATA_FOCUSED &&
        (UNITDATA_FOCUSED->iID != session.target || !Monster(*UNITDATA_FOCUSED)))
        Release();
    if (session.drop >= 0 && !SameDrop()) Release();

    const DWORD now = TICKCOUNT;
    if (now - session.lastTick < 150) return;
    session.lastTick = now;
    // RenderDropItemOverride normally expires these. The minimized window
    // skips rendering, so free expired slots here as well.
    if (MINIMIZED_GAME && now - session.cleanup >= 1000)
    {
        session.cleanup = now;
        for (auto& item : saItemsStage)
            if (item.bActive && Engine::WorldTime() - item.dwLastUpdate > ITEM_TRANS_LIMIT_TIME)
                CloseDropItemView(&item);
    }
    InviteNearbyPlayer(now);
    if (Drink(now)) return;
    switch (UNITDATA->psModelAnimation->iType)
    {
        case ANIMATIONTYPE_Idle: case ANIMATIONTYPE_Walking: case ANIMATIONTYPE_Running: break;
        case ANIMATIONTYPE_Attack: case ANIMATIONTYPE_Skill:
            // Re-evaluate before the next swing even for continuous attacks.
            if (session.target)
            {
                auto target = Target(now);
                if (target && target->iID == session.target) AttackTarget(*target, now);
                else Release();
            }
            return;
        default: return;
    }

    int home = DistanceSquared(UNITDATA->sPosition, session.origin);
    if (home == INT_MAX) { Stop("Outside hunting area"); return; }
    if (session.returning && home <= 32 * 32) Release();
    if (session.returning || home > config.radius * config.radius)
    {
        ReturnHome(now, home);
        return;
    }

    if (Rebuff(now)) return;
    // The engine can clear focus between swings. Reacquire the same ID
    // without resetting the progress timer for a blocked target.
    if (!session.target && Loot(now)) return;
    if (auto target = Target(now)) AttackTarget(*target, now);
    else if (home > 48 * 48) ReturnHome(now, home);
    else
    {
        if (session.target) Release();
        status = "Waiting for monsters";
    }
}

namespace
{
enum PanelTab { CombatTab, PotionsTab, LootTab, PartyTab, SessionTab };
const DWORD huntColor = 0xFFFFC35F;

bool ShowRanges()
{
    return panel && tab == CombatTab && profileID && InWorld() && !ISBIGMAP && !MESSAGEBOX->IsOpen();
}

template<class Project>
void DrawRanges(bool map, Project project)
{
    const auto& player = UNITDATA->sPosition;
    const auto& origin = session.running && !session.manualWalk ? session.origin : player;
    const int steps = map ? 64 : 128;
    D3DXVECTOR2 points[129];
    int count = 0;
    auto flush = [&]()
    {
        float width = map ? 3.5f : 5.0f;
        if (count >= 2) GRAPHICENGINE->DrawPolyline(points, count, width, huntColor);
        count = 0;
    };
    for (int i = 0; i <= steps; ++i)
    {
        float a = 2.0f * D3DX_PI * i / steps;
        Point3D point(origin.iX + int(cosf(a) * (config.radius << 8)), origin.iY,
                      origin.iZ + int(sinf(a) * (config.radius << 8)));
        if (project(point, points[count])) ++count;
        else flush(); // Never connect across the camera's near plane.
    }
    flush();
}
}

void RenderMapRanges(const Point3D& center, int x, int y, int scale)
{
    if (!ShowRanges() || scale <= 0) return;
    DrawRanges(true, [&](const Point3D& point, D3DXVECTOR2& screen)
    {
        screen.x = x + float(point.iX - center.iX) / scale;
        screen.y = y - float(point.iZ - center.iZ) / scale;
        return true;
    });
}

void RenderWorldRanges(int x, int y, int z, int pitch, int yaw, int roll)
{
    if (!ShowRanges()) return;
    auto stage = UNITDATA->iLoadedMapIndex == 0 ? STAGE1 : STAGE2;
    if (!stage) return;
    RENDERER->SetCameraPosition(x, y, z, pitch, yaw, roll);
    DrawRanges(false, [&](const Point3D& point, D3DXVECTOR2& screen)
    {
        int floor = stage->GetHighestPoint(point.iX, point.iY, point.iZ, 64 << 8);
        if (floor == -32767 || abs(floor - point.iY) > (65 << 8)) return false;
        RECT rect{};
        Point2D pos;
        int depth = RENDERER->GetRectangle2D(point.iX, floor + (2 << 8), point.iZ, 256, 256, &rect, &pos);
        if (depth <= 0 || abs(pos.iX) > 4 * RESOLUTION_WIDTH || abs(pos.iY) > 4 * RESOLUTION_HEIGHT)
            return false;
        screen = D3DXVECTOR2(float(pos.iX), float(pos.iY));
        return true;
    });
}

namespace
{
const int Width = 720;
const DWORD gold = 0xFFFFD997, pale = 0xFFF0F4F5, muted = 0xFFC1D4DF, mint = 0xFF81E7BC;
const char* tabs[] = { "Combat", "Potions", "Loot", "Party", "Session" };
const int TabCount = _countof(tabs);
int PanelHeight()
{
    switch (tab)
    {
        case CombatTab: return 470;
        case PotionsTab: return 400;
        case PartyTab: return 410;
        case SessionTab: return session.started && session.player == profileID ? 420 : 350;
        default: return 452;
    }
}

Rectangle2D Badge() { return Rectangle2D(RESOLUTION_WIDTH - 204, 8, 128, 42); }
Rectangle2D Panel()
{
    const int height = PanelHeight();
    if (panelX < 0 || panelY < 0)
    {
        panelX = (RESOLUTION_WIDTH - Width) / 2;
        panelY = (RESOLUTION_HEIGHT - height) / 2;
    }
    panelX = max(0, min(panelX, max(0, RESOLUTION_WIDTH - Width)));
    panelY = max(0, min(panelY, max(0, RESOLUTION_HEIGHT - height)));
    return Rectangle2D(panelX, panelY, Width, height);
}
bool Hover(Rectangle2D box) { return MOUSEHANDLER->GetPosition()->Inside(box); }

void Fill(Rectangle2D r, DWORD color)
{
    GRAPHICENGINE->DrawRectangle2D(r, color);
}

void Label(Rectangle2D r, const char* text, DWORD color, bool center = false, bool heading = false)
{
    RECT rect = { r.iX, r.iY, r.iX + r.iWidth, r.iY + r.iHeight };
    // D3DXFont draws nothing with DT_END_ELLIPSIS on the legacy client.
    static const int font = FONTHANDLER->CreateFont("Arial", 16, 0, FALSE, FALSE, -1);
    static const int title = FONTHANDLER->CreateFont("Arial", 19, 0, FALSE, TRUE, -1);
    FONTHANDLER->Draw(heading ? title : font, rect, text, -1, DT_SINGLELINE | DT_VCENTER |
        (center ? DT_CENTER : DT_LEFT), color);
}

void Button(Rectangle2D box, const char* text, bool active = false, DWORD color = pale)
{
    Fill(box, Hover(box) ? 0xFF406075 : active ? 0xFF245653 : 0xFF243D50);
    Label(box, text, color, true);
}

// Use the skill board's full-size 49 x 46 buttons. LoadImage adds a
// reference even for cached files, so only request each skill once.
UI::Image* SkillIcon(Skill* skill)
{
    const DWORD id = skill ? skill->iID : 0;
    auto found = skillIcons.find(id);
    if (found != skillIcons.end()) return found->second;
    auto flag = UNITDATA->sCharacterData.iFlag;
    const char* folder = flag == CLASSFLAG_Mechanician ? "Mecha" : GetCharacterClassStringByFlag(flag);
    auto icon = skill
        ? UI::ImageLoader::LoadImage("image\\Sinimage\\skill\\%s\\Button\\%s.bmp", folder, skill->szFileName)
        : UI::ImageLoader::LoadImage("image\\Sinimage\\skill\\Skill_Normal.bmp");
    skillIcons.emplace(id, icon);
    return icon;
}

bool Adjust(int& value, int move, int step, int low, int high)
{
    if (!move) return false;
    value += step * move;
    if (value > high) value = low;
    if (value < low) value = high;
    return true;
}

// Keep both range steppers available while the center of the screen is clear.
void BuffControls(Rectangle2D r, bool click)
{
    const int x = r.iX + 370, y = r.iY + 117, rowHeight = 32, rowStep = 33;
    int row = 0, available = 0, enabled = 0;
    for (auto& skill : USESKILLS.saUseSkill) if (EligibleBuff(skill)) ++available;
    for (int i = 0; i < MaxBuffSlots; ++i) if (config.buffSkills[i]) ++enabled;
    if (!click)
        Label({x, r.iY + 101, 332, 14}, FormatString("%d enabled   /   %d learned", enabled, available), muted);

    for (auto& skill : USESKILLS.saUseSkill)
    {
        if (!EligibleBuff(skill)) continue;
        const int top = y + row++ * rowStep;
        if (row > 7) break;
        const int position = config.BuffPosition(skill.iID);
        Rectangle2D item(x, top, 332, rowHeight);
        Rectangle2D toggle(x, top, 36, rowHeight);
        Rectangle2D up(x + 260, top, 34, rowHeight), down(x + 298, top, 34, rowHeight);
        if (click)
        {
            if (session.running) continue;
            if (Hover(toggle))
            {
                config.ToggleBuff(skill.iID);
                config.Profile(true);
            }
            else if (Hover(up) && position > 0)
            {
                config.MoveBuff(skill.iID, -1);
                config.Profile(true);
            }
            else if (Hover(down) && position >= 0 && position + 1 < MaxBuffSlots && config.buffSkills[position + 1])
            {
                config.MoveBuff(skill.iID, 1);
                config.Profile(true);
            }
            continue;
        }

        const bool active = position >= 0;
        Fill(item, active ? 0xFF1A3D3A : 0xFF182D3C);
        Button(toggle, active ? "ON" : "OFF", active, active ? mint : muted);
        auto icon = SkillIcon(&skill);
        if (icon) UI::ImageRender::Render(icon, x + 42, top + 1, 30, 30, 0, 0,
            active ? 0xFFFFFFFF : 0xAABBBBBB);
        Label({x + 78, top, 140, rowHeight}, skill.szName, active ? pale : muted);
        Label({x + 224, top, 32, rowHeight}, active ? FormatString("%d", position + 1) : "-", active ? gold : muted, true);
        Button(up, "^", active && position > 0, active && position > 0 ? pale : muted);
        Button(down, "v", active && position >= 0 && position + 1 < MaxBuffSlots && config.buffSkills[position + 1],
            active && position >= 0 && position + 1 < MaxBuffSlots && config.buffSkills[position + 1] ? pale : muted);
    }
    if (!click && available == 0)
        Label({x, y, 332, 36}, "No supported buffs learned", muted, true);
}

void PotionLoot(Rectangle2D r, bool click)
{
    const int x = r.iX + (Width - 464) / 2, y = r.iY + 140;
    const char* tiers[] = { "Mini", "Medium", "Great", "Mystic", "Grand" };
    const char* names[] = { "HP", "MP", "SP" };
    const char codes[] = { 'L', 'M', 'S' };
    Rectangle2D all(x + 150, y, 56, 26), none(x + 211, y, 56, 26);
    if (click)
    {
        if (session.running) return;
        if (Hover(all)) config.potionMask = AllPotions;
        else if (Hover(none)) config.potionMask = 0;
    }
    else
    {
        Label({x, y, 148, 26}, "Potion pickup", gold);
        Button(all, "All", config.potionMask == AllPotions);
        Button(none, "None", !config.potionMask);
        Label({x + 272, y, 192, 26}, "Select bottles to customize", muted, true);
        for (int t = 0; t < PotionTiers; ++t)
            Label({x + 34 + 52*t, y + 29, 52, 22}, tiers[t], muted, true);
        Label({x + 294, y + 29, 54, 22}, "Held", muted, true);
        Label({x + 348, y + 29, 116, 22}, "Limit", muted, true);
    }

    const PotionStock stock;
    for (int k = 0; k < PotionKinds; ++k)
    {
        int top = y + 54 + k * 38;
        int& limit = config.limits[k];
        Rectangle2D minus(x + 348, top, 27, 33), plus(x + 437, top, 27, 33);
        if (click)
        {
            int step = KEYBOARDHANDLER->IsKeyDown(VK_SHIFT) ? 1 : 10;
            int next = limit + (Hover(plus) - Hover(minus)) * step;
            limit = next < 0 ? 0 : next > MaxLimit ? MaxLimit : next;
        }
        else
        {
            Label({x, top, 34, 33}, names[k], pale);
            Label({x + 294, top, 54, 33}, FormatString("%d", stock.count[k]),
                limit && stock.count[k] >= limit ? gold : pale, true);
            Label({x + 375, top, 62, 33}, limit ? FormatString("%d", limit) : "No cap", mint, true);
            if (!session.running) { Button(minus, "-"); Button(plus, "+"); }
        }
        for (int t = 0; t < PotionTiers; ++t)
        {
            Rectangle2D cell(x + 36 + 52*t, top, 48, 33);
            int bit = PotionBit(k, t);
            if (click)
            {
                if (Hover(cell)) config.potionMask ^= bit;
                continue;
            }
            auto& icon = potionIcons[k][t];
            if (!icon) icon = UI::ImageLoader::LoadImage("image\\Sinimage\\Items\\Potion\\itP%c10%d.bmp", codes[k], t + 1);
            bool active = (config.potionMask & bit) != 0;
            Fill(cell, active ? mint : 0xFF365062);
            Fill({cell.iX + 1, top + 1, 46, 31}, Hover(cell) ? 0xFF426074 : active ? 0xFF1A514C : 0xFF172B39);
            if (icon) UI::ImageRender::Render(icon, cell.iX + 13, top + 5, 22, 22, 0, 0,
                active ? 0xFFFFFFFF : 0xAABBBBBB);
        }
    }
    if (click) config.Profile(true);
    else Label({x, y + 169, 464, 24}, "Limits count bag and belt.  +/- 10   |   Shift for 1", muted, true);
}

// Drawing and hit testing use the same rectangles, including after a resize.
void Options(Rectangle2D r, bool click)
{
    int top = r.iY + (tab == CombatTab ? 110 : 94);
    const bool editable = !session.running;
    bool changed = false;
    auto control = [&](const char* name, const char* value, int role = -1, int toggleState = -1, DWORD accent = muted)
    {
        const bool skillRow = role >= 0;
        const int h = skillRow ? (tab == CombatTab ? 44 : 52) : 44;
        const int y = top;
        top += h + (tab == CombatTab ? 4 : 8);
        const bool combat = tab == CombatTab;
        const bool party = tab == PartyTab;
        const bool potions = tab == PotionsTab;
        const bool sessionTab = tab == SessionTab;
        const int groupWidth = combat ? 340 : party ? 500 : potions ? 550 : sessionTab ? 500 : Width - 36;
        const int groupX = combat ? r.iX + 18 : r.iX + (Width - groupWidth) / 2;
        const int previousX = combat ? 120 : 154;
        const int fieldX = combat ? 150 : 190;
        const int nextX = groupWidth - 34;
        Rectangle2D prev(groupX + previousX, y, combat ? 28 : 34, h);
        Rectangle2D next(groupX + nextX, y, combat ? 28 : 34, h);
        Rectangle2D field(groupX + fieldX, y, nextX - fieldX - 2, h);
        if (click)
        {
            if (!editable) return 0;
            if (Hover(prev)) return -1;
            if (Hover(next) || (toggleState >= 0 && Hover(field))) return 1;
            return 0;
        }

        Fill({groupX, y, groupWidth, h}, 0xFF182D3C);
        Label({groupX + 12, y, combat ? 102 : 140, h}, name, accent);
        if (skillRow)
        {
            auto selected = config.Selected((Role)role);
            bool automatic = config.skills[role] == -1;
            auto icon = selected || role == Single ? SkillIcon(selected) : nullptr;
            if (icon)
                UI::ImageRender::Render(icon, field.iX + (combat ? 2 : 4), y + (combat ? 2 : 2),
                    combat ? 40 : 49, combat ? 40 : 46, 0, 0, 0xFFFFFFFF);
            const char* detail = selected ? FormatString("%sLevel %d", automatic ? "Auto   /   " : "", selected->iLevel)
                : automatic ? "Auto   /   None learned" : role == Single ? "Standard attack" : "Disabled";
            const int textX = field.iX + (combat ? 44 : 62);
            Label({textX, y + 2, field.iWidth - (combat ? 46 : 65), 19}, selected ? selected->szName : value, pale);
            Label({textX, y + (combat ? 21 : 24), field.iWidth - (combat ? 46 : 65), 19}, detail, automatic ? mint : muted);
        }
        else
        {
            Fill(field, toggleState >= 0 && editable && Hover(field) ? 0xFF304956 : 0xFF122332);
            Label(field, value, toggleState == 1 ? mint : pale, true);
        }
        if (editable)
        {
            Button(prev, "<");
            Button(next, ">");
        }
        return 0;
    };
    auto number = [&](const char* name, int& field, int step, int lo, int hi, const char* suffix, DWORD accent = muted)
    {
        int move = control(name, field ? FormatString("%d%s", field, suffix) : "Off", -1, -1, accent);
        if (Adjust(field, move, step, lo, hi)) changed = true;
    };
    auto toggle = [&](const char* name, int& field)
    {
        if (control(name, field ? "On" : "Off", -1, field)) { field = !field; changed = true; }
    };
    auto skill = [&](const char* name, Role role)
    {
        int move = control(name, role == Single ? "Basic attack" : "Off", role);
        if (move) { config.Cycle(role, move); changed = true; }
    };
    switch (tab)
    {
        case CombatTab:
            if (!click)
            {
                Label({r.iX + 28, r.iY + 82, 310, 18}, "ATTACK", gold);
                Label({r.iX + 370, r.iY + 82, 332, 18}, "BUFF PRIORITY", gold);
            }
            skill("Single target", Single);
            skill("Area skill", Area);
            number("Use area at", config.threshold, 1, 2, 10, " monsters");
            toggle("Target bosses", config.bosses);
            number("Hunt range", config.radius, 100, 100, 1200, " units", huntColor);
            BuffControls(r, click);
            if (!click) Label({r.iX + 28, r.iY + 349, 324, 19}, "Applies to combat and loot pickup.", muted);
            break;
        case PotionsTab:
            number("Health below", config.hp, 5, 0, 95, "%");
            number("Mana below", config.mp, 5, 0, 95, "%");
            number("Stamina below", config.sp, 5, 0, 95, "%");
            if (!click)
            {
                Fill({r.iX + 85, r.iY + 252, Width - 170, 1}, 0xFF365062);
                Label({r.iX + 85, r.iY + 260, Width - 170, 20},
                    "Uses potion belt slots first, then either inventory page.", muted, true);
                Label({r.iX + 85, r.iY + 282, Width - 170, 20},
                    "If you run out, hunting continues. Set a threshold to Off to disable it.", muted, true);
            }
            break;
        case LootTab:
        {
            auto lootToggle = [&](int x, const char* name, int& field)
            {
                Rectangle2D box(x, top, 229, 30);
                if (click)
                {
                    if (editable && Hover(box)) { field = !field; changed = true; }
                }
                else Button(box, FormatString("%s    %s", name, field ? "On" : "Off"), field != 0, field ? mint : pale);
            };
            const int lootX = r.iX + (Width - 464) / 2;
            lootToggle(lootX, "Gold", config.gold);
            lootToggle(lootX + 235, "Other items", config.items);
            if (!click || MOUSEHANDLER->GetPosition()->iY >= r.iY + 140) PotionLoot(r, click);
            if (!click) Label({r.iX + 128, r.iY + 334, 464, 22},
                "Fills your current bag first, then the other page.", muted, true);
            break;
        }
        case PartyTab:
            toggle("Auto accept", config.autoAccept);
            toggle("Auto invite", config.autoInvite);
            if (!click)
            {
                auto count = PARTYHANDLER->GetPartyData().iMembersCount;
                Label({r.iX + 110, r.iY + 205, 500, 22},
                    count ? FormatString("Party members    %d / %d", count, MAX_PARTY_MEMBERS) : "Playing solo", gold);
            }
            if (!click)
            {
                Fill({r.iX + 110, r.iY + 239, 500, 1}, 0xFF365062);
                Label({r.iX + 110, r.iY + 248, 500, 20}, SETTINGSHANDLER->GetModel()->GetSettings().bNoPartyRequest ?
                    "Party requests are disabled in Game Settings." : "Auto accept joins parties while you hunt.", muted);
                Label({r.iX + 110, r.iY + 272, 500, 19},
                    "Leaders invite nearby players within 10 levels.", muted);
                Label({r.iX + 110, r.iY + 295, 500, 19},
                    "Each player gets one invite per hunt.", muted);
            }
            break;
        case SessionTab:
            if (!click && session.started && session.player == profileID)
            {
                const DWORD until = session.running && !session.manualWalk ? TICKCOUNT : session.ended;
                DWORD seconds = (until - session.started - session.pausedMs) / 1000;
                INT64 exp = session.running ? CHARACTERGAME->GetEXP() - session.initialExp : session.exp;
                int coins = session.running ? UNITDATA->sCharacterData.iGold - session.initialGold : session.coins;
                auto stat = [&](const char* name, const char* value)
                {
                    const int x = r.iX + (Width - 500) / 2;
                    Fill({x, top, 500, 44}, 0xFF182D3C);
                    Label({x + 12, top, 140, 44}, name, muted);
                    Label({x + 152, top, 336, 44}, value, gold, true);
                    top += 52;
                };
                stat("Hunt time", FormatString("%02u : %02u : %02u", seconds / 3600, seconds / 60 % 60, seconds % 60));
                stat("EXP change", FormatString("%+lld", exp));
                stat("Gold change", FormatString("%+d", coins));
                Label({r.iX + 110, r.iY + 270, 500, 19},
                    "F8 starts or stops a hunt. Click outside the panel to stop.", muted);
                Label({r.iX + 110, r.iY + 296, 500, 19},
                    "The hunt continues while the client is minimized.", muted);
            }
            else
            {
                Fill({r.iX + 110, r.iY + 118, 500, 72}, 0xFF182D3C);
                Label({r.iX + 130, r.iY + 124, 460, 27}, "No hunt recorded yet", gold, true);
                Label({r.iX + 130, r.iY + 153, 460, 25}, "Start a hunt to track time, EXP and gold.", muted, true);
                Fill({r.iX + 110, r.iY + 204, 500, 1}, 0xFF365062);
                Label({r.iX + 110, r.iY + 214, 500, 22}, "F8 starts or stops a hunt. Click outside the panel to stop.", muted);
                Label({r.iX + 110, r.iY + 238, 500, 19}, "The hunt continues while the client is minimized.", muted);
            }
            break;
    }
    if (changed) config.Profile(true);
}

Rectangle2D Action(Rectangle2D r) { return {r.iX + 16, r.iY + r.iHeight - 56, Width - 32, 40}; }
Rectangle2D CloseButton(Rectangle2D r) { return {r.iX + Width - 41, r.iY + 10, 25, 24}; }
Rectangle2D Tab(Rectangle2D r, int i)
{
    const int tabWidth = (Width - 36 - 6 * (TabCount - 1)) / TabCount;
    return {r.iX + 18 + (tabWidth + 6) * i, r.iY + 48, tabWidth, 32};
}
#include "PartyFinder.inl"

bool capture = false;
}

void OnMouseMove(CMouse* mouse)
{
    if (!dragging || !panel || !mouse) return;
    const auto* position = MOUSEHANDLER->GetPosition();
    if (!position) return;
    panelX = position->iX - dragOffsetX;
    panelY = position->iY - dragOffsetY;
    panelX = max(0, min(panelX, max(0, RESOLUTION_WIDTH - Width)));
    panelY = max(0, min(panelY, max(0, RESOLUTION_HEIGHT - (PanelHeight()))));
}

void Render()
{
    if (!InWorld() || !profileID || MESSAGEBOX->IsOpen()) return;
    auto b = Badge();
    const bool exhausted = allowance.Remaining(TICKCOUNT) == 0;
    const DWORD accent = exhausted ? 0xFF969696 : session.manualWalk ? 0xFFFFCC73 : session.running ? mint : gold;
    Fill(b, 0xFF281B12);
    Fill({b.iX+1,b.iY+1,b.iWidth-2,b.iHeight-2}, accent);
    Fill({b.iX+2,b.iY+2,b.iWidth-4,b.iHeight-4}, Hover(b) ? 0xFF40382D : 0xFF18171B);
    // Bevel the rim and place a small stud at each corner.
    const DWORD brass = exhausted ? 0xFF626262 : 0xFF906130;
    Fill({b.iX+3,b.iY+2,b.iWidth-6,1}, brass);
    Fill({b.iX+3,b.iY+b.iHeight-3,b.iWidth-6,1}, brass);
    Fill({b.iX+40,b.iY+6,1,b.iHeight-12}, brass);
    for (int x : {b.iX+2,b.iX+b.iWidth-3})
        for (int y : {b.iY+2,b.iY+b.iHeight-3})
        {
            Fill({x-2,y-1,5,3}, brass);
            Fill({x-1,y-2,3,5}, brass);
            Fill({x-1,y-1,2,2}, accent);
        }
    if (!badgeLoadAttempted)
    {
        badgeLoadAttempted = true;
        groupIcon = UI::ImageLoader::LoadImage("game\\images\\autoplay\\party.png");
        swordsIcon = UI::ImageLoader::LoadImage("game\\images\\autoplay\\swords.png");
        runIcon = UI::ImageLoader::LoadImage("game\\images\\autoplay\\run.png");
    }
    DrawFinderBadge();
    auto* badgeIcon = session.manualWalk && runIcon ? runIcon : swordsIcon;
    if (badgeIcon && badgeIcon->GetTexture() && badgeIcon->GetWidth() > 0)
        UI::ImageRender::Render(badgeIcon->GetTexture(), b.iX+6, b.iY+5, badgeIcon->GetWidth(),
            badgeIcon->GetHeight(), 0, 0, accent, 32.0f / badgeIcon->GetWidth());
    else
        Label({b.iX+3,b.iY,35,b.iHeight}, ">", accent, true, true);
    Label({b.iX+38,b.iY+2,86,19}, session.manualWalk ? "WALK" :
        session.running ? "HUNTING" : "AUTO PLAY", accent, true);
    Label({b.iX+38,b.iY+20,86,19}, TimeLabel(), exhausted ? accent : pale, true);
    if (finder.open) { FinderPanel(false); return; }
    if (!panel) return;

    auto r = Panel();
    Fill({r.iX + 4, r.iY + 5, Width, r.iHeight}, 0x88000000);
    Fill(r, 0xFFAD8A52);
    Fill({r.iX + 1, r.iY + 1, Width - 2, r.iHeight - 2}, 0xFC101E2B);
    Fill({r.iX + 2, r.iY + 2, Width - 4, 40}, 0xFF162C3A);
    Button(CloseButton(r), "X");
    Label({r.iX + 18, r.iY + 5, 120, 32}, "AUTO PLAY", gold, false, true);
    Label({r.iX + 154, r.iY + 6, 288, 30},
        session.running ? "Hunting   /   Stop to edit settings" : "Settings saved per character", muted);
    Label({r.iX + 465, r.iY + 6, 195, 30}, TimeLabel(), accent, true);
    for (int i = 0; i < TabCount; ++i)
    {
        auto box = Tab(r, i);
        Button(box, tabs[i], tab == i, tab == i ? mint : pale);
        if (tab == i) Fill({box.iX, box.iY + box.iHeight - 2, box.iWidth, 2}, mint);
    }
    Options(r, false);
    const char* blocked = exhausted ? "Daily hour used. Resets at 00:00 server time" :
        session.running ? nullptr : BlockReason();
    const char* message = blocked ? blocked : status;
    Label({r.iX + 15, r.iY + r.iHeight - 91, Width - 30, 30}, message,
        session.running ? mint : gold, true);
    auto action = Action(r);
    Fill(action, blocked ? 0xFF243D50 : session.running ? (Hover(action) ? 0xFF8A443D : 0xFF623633)
        : (Hover(action) ? 0xFF257769 : 0xFF1A574E));
    Label(action, session.running ? "STOP HUNTING   [F8]" : blocked ? "HUNT UNAVAILABLE" : "START HUNTING   [F8]",
        blocked ? muted : session.running ? 0xFFFFD2B8 : mint, true, true);
}

bool OnMouseClick(CMouse* mouse)
{
    auto event = mouse->GetEvent();
    if (event == EMouseEvent::ClickUpL && capture) { capture = false; dragging = false; return true; }
    if (!InWorld() || !profileID) return false;
    const bool showControls = !MESSAGEBOX->IsOpen();
    bool left = event == EMouseEvent::ClickDownL;
    if (showControls && finder.open && Hover(FinderBox()))
    {
        if (left) { capture = true; FinderPanel(true); }
        return true;
    }
    if (showControls && Hover(FinderBadge()) && !(panel && Hover(Panel())))
    {
        if (left)
        {
            capture = true;
            panel = false;
            finder.open = !finder.open;
            if (finder.open)
            {
                finder.opened = TICKCOUNT;
                finder.received = false;
                finder.data = PartyFinder::Result{};
                QueryFinder(PartyFinder::Browse, 0);
            }
        }
        return true;
    }
    if (showControls && Hover(Badge()) && !(panel && Hover(Panel())))
    {
        if (left)
        {
            finder.open = false;
            panel = !panel;
            panelX = (RESOLUTION_WIDTH - Width) / 2;
            panelY = (RESOLUTION_HEIGHT - PanelHeight()) / 2;
            capture = true;
        }
        return true;
    }
    auto r = Panel();
    if (showControls && panel && Hover(r))
    {
        if (left)
        {
            capture = true;
            Rectangle2D titleBar(r.iX + 2, r.iY + 2, Width - 48, 40);
            if (Hover(CloseButton(r))) panel = false;
            else if (Hover(titleBar))
            {
                dragging = true;
                dragOffsetX = MOUSEHANDLER->GetPosition()->iX - r.iX;
                dragOffsetY = MOUSEHANDLER->GetPosition()->iY - r.iY;
            }
            else if (Hover(Action(r)))
            {
                if (session.running) Stop("Stopped");
                else Start();
            }
            else
            {
                for (int i = 0; i < TabCount; ++i)
                    if (Hover(Tab(r, i))) { tab = i; break; }
                Options(r, true);
            }
        }
        return true;
    }
    if (left || event == EMouseEvent::ClickDownR)
        panel = false;
    return false;
}

bool OnKeyPress(CKeyboard* keyboard)
{
    if (keyboard->GetEvent() != EKeyboardEvent::KeyDown) return false;
    if (keyboard->GetKey() == VK_ESCAPE && finder.open) { finder.open = false; return true; }
    if (keyboard->GetKey() == VK_ESCAPE && panel) { panel = false; return true; }
    if (keyboard->GetKey() == VK_F8 && InWorld() && profileID == UNITDATA->iID)
    {
        if (session.running) Stop("Stopped");
        else if (!MESSAGEBOX->IsOpen()) { finder.open = false; Start(); }
        return true;
    }
    return false;
}
}
