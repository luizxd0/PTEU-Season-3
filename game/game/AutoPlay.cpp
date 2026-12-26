#include "stdafx.h"
#include "HudPanel.h"
#include "Dex.h"
#include "Market.h"
#include "SocialWindow.h"
#include "AutoPlay.h"
#include "CrystalStack.h"
#include "QuestNavigator.h"
#include "AutoWalk.h"
#include "../../shared/PartyFinder.h"
#include "AutoPlayRules.h"
#include "AutoPlayAllowance.h"
#include <cmath>
#include <map>
#include <set>
#include <vector>

extern DropItemView saItemsStage[1024];
BOOL __cdecl OpenPlaySkill(Skill* skill);
bool __cdecl PlaySkillAttack(Skill* skill, UnitData* target);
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
    Skill* UsedSkill() { return reinterpret_cast<Skill*>(READDWORD(0x03673B78)); } // The last one played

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
const int MaxBuffSlots = sizeof(UseSkill::saUseSkill) / sizeof(Skill);

struct SkillProfile
{
    SkillTraits traits;
    SkillDamage damage;
    SkillUse use = SkillUse::None;
    int level = 0;
    DWORD updated = 0;
};
std::map<DWORD, SkillProfile> skillProfiles;

// The tooltip does not say how often these strike in one cast, as that is part
// of the attack animation. A skill missing here still works and counts as one hit.
void ReadStrikes(int id, SkillDamage& damage)
{
    switch (id)
    {
        case SKILLID_PreciseHit: damage.hits = 2; damage.base = 2; break; // Doubles attack power
        case SKILLID_VigorBall: damage.hits = 2; damage.base = 0; break;  // Boost replaces attack power
        case SKILLID_ChainLance: case SKILLID_Destroyer: damage.hits = 3; break;
        case SKILLID_DoubleImpact: case SKILLID_BoneCrash: case SKILLID_AvengingCrash:
        case SKILLID_GrandSmash: case SKILLID_Vengeance: case SKILLID_DoubleCrash:
        case SKILLID_GrandCross: case SKILLID_Meteorite: case SKILLID_RunningHit:
        case SKILLID_SoreBlade: case SKILLID_GustSlash: case SKILLID_Cripple:
        case SKILLID_NinjaShadow: case SKILLID_DarkWave: case SKILLID_Scratch: damage.hits = 2; break;
    }
}

// Every skill is recognized from the data the game already has, so skills
// added or changed on the server need no list here. Refreshed regularly as the
// values arrive after login and can be reloaded.
const SkillProfile& ProfileOf(const Skill& skill)
{
    auto& profile = skillProfiles[skill.iID];
    if (profile.level == skill.iLevel && TICKCOUNT - profile.updated < 1000) return profile;

    const auto id = (ESkillID)skill.iID;
    const int type = skill.sSkillInfo.eSkillType;
    SkillTraits traits;
    traits.passive = type == SKILLTYPE_Passive || SKILLMANAGERHANDLER->IsPassiveSkill(id);
    traits.targeted = (type & SKILLTYPE_Left) != 0;
    traits.timerIcon = skill.szIconName[0] != 0;
    traits.buff = SKILLMANAGERHANDLER->IsBuffSkill(id) != FALSE;
    traits.debuff = SKILLMANAGERHANDLER->IsDebuffSkill(id) != FALSE;
    traits.summon = SKILLMANAGERHANDLER->IsSummonSkill(id) != FALSE;
    SkillDamage damage;
    UI::SkillInfoBox::SkillLines chained;
    for (const auto& line : SKILLINFOBOX->DescribeSkill(id, skill.iLevel - 1, &chained))
    {
        traits.ReadLine(line.first.c_str(), line.second.c_str());
        damage.ReadLine(line.first.c_str(), line.second.c_str(), false);
    }
    for (const auto& line : chained)
        damage.ReadLine(line.first.c_str(), line.second.c_str(), true);
    ReadStrikes(skill.iID, damage);

    profile.traits = traits;
    profile.damage = damage;
    profile.use = Classify(traits);
    profile.level = skill.iLevel;
    profile.updated = TICKCOUNT;
    return profile;
}

SkillUse UseOf(const Skill& skill)
{
    if (!skill.iID || skill.iLevel < 1 || skill.iLevel > 10 || SKILLDATAHANDLER->IsSkillLocked(skill.iID))
        return SkillUse::None;
    return ProfileOf(skill).use;
}

SkillUse UseFor(Role role) { return role == Area ? SkillUse::Area : SkillUse::Single; }

// Auto only takes skills made for the slot. By hand any skill but a buff can go there.
bool Eligible(const Skill& skill, Role role) { return UseOf(skill) == UseFor(role); }
bool Selectable(const Skill& skill)
{
    const SkillUse use = UseOf(skill);
    return use != SkillUse::None && use != SkillUse::Buff;
}

bool EligibleBuff(const Skill& skill) { return UseOf(skill) == SkillUse::Buff; }

// These need a target but strike around the caster. This only affects how
// many monsters are counted. Any other targeted skill strikes around its target.
bool StrikesAroundCaster(const Skill& skill)
{
    if (!ProfileOf(skill).traits.targeted) return true;
    switch (skill.iID)
    {
        case SKILLID_Tornado: case SKILLID_CycloneStrike: case SKILLID_Brandish:
        case SKILLID_Diastrophism: case SKILLID_DivineLightning: return true;
    }
    return false;
}

// Healing also takes a target, but here it is meant for the player and not for the monster.
bool CastOnSpot(const Skill& skill) { return !ProfileOf(skill).traits.targeted || skill.iID == SKILLID_Healing; }

// The damage of one cast, to compare skills.
double Strength(const Skill& skill)
{
    const auto& unit = UNITDATA->sCharacterData;
    const auto& profile = ProfileOf(skill);
    // Stuns and slows that deal no damage only serve when nothing else is learned.
    return profile.damage.PerCast(max(1.0, (double(unit.iMinDamage) + unit.iMaxDamage) / 2)) +
        (profile.traits.targeted && !profile.traits.debuff ? 0.01 : 0);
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
    int radius = 300, threshold = 3, hp = 60, mp = 30, sp = 20;
    int gold = 1, items = 0, bosses = 0;
    int autoAccept = 0, autoInvite = 0;
    int nextQuest = 1, handIn = 1;
    int potionMask = 0, limits[PotionKinds] = {}; // Zero limit means unlimited.
    int skills[2] = { -1, -1 }; // -1 selects a learned attack skill.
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
        field("MinimumHits", threshold, 1, 10);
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
        field("NextQuest", nextQuest, 0, 1);
        field("HandInQuests", handIn, 0, 1);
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

    bool Auto(Role role) const { return skills[role] == -1; }

    // The chosen skill. Auto finds the one dealing the most damage per cast,
    // optionally among those that can be used right now.
    Skill* Selected(Role role, bool (*usable)(Skill*) = nullptr) const
    {
        Skill* best = nullptr;
        double bestScore = 0;
        for (auto& skill : USESKILLS.saUseSkill)
        {
            if (!Auto(role))
            {
                if (skills[role] == skill.iID && Selectable(skill)) return &skill;
                continue;
            }
            if (!Eligible(skill, role) || (usable && !usable(&skill))) continue;
            const double score = Strength(skill);
            if (best && score <= bestScore) continue;
            best = &skill;
            bestScore = score;
        }
        return best;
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
        std::vector<SkillChoice> choices;
        for (auto& skill : USESKILLS.saUseSkill)
            if (Selectable(skill)) choices.push_back({ int(skill.iID), UseOf(skill), Strength(skill) });
        SortChoices(choices, UseFor(role));
        std::vector<int> ids = { 0, -1 };
        for (const auto& choice : choices) ids.push_back(choice.id);
        const int count = int(ids.size());
        const int index = int(std::find(ids.begin(), ids.end(), skills[role]) - ids.begin()) % count;
        skills[role] = ids[(index + step + count) % count];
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

} config;

struct Session
{
    bool running = false, returning = false, manualWalk = false;
    int map = -1, player = 0, target = 0, skipped = 0;
    DWORD started = 0, lastTick = 0, lastPotion = 0, lastBuff = 0, skipTime = 0, cleanup = 0;
    std::map<DWORD, DWORD> lastBuffAttempt; // By skill, as the order can change
    struct Rest { DWORD since, time; };
    std::map<DWORD, Rest> rests; // Skills that wait before they are used again
    DWORD lastCast = 0;          // On the spot
    DWORD skillSince = 0;        // When the current skill was chosen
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
    int hp = 0;
    DWORD hurt = 0, loading = 0, settled = 0;
    Point3D spot; // Where auto pathing last made progress
} session;

std::map<DWORD, UI::Image*> skillIcons;
UI::Image* potionIcons[PotionKinds][PotionTiers] = {};
struct FinderState
{
    bool open = false, received = false;
    bool pending = false, editing = false, mapList = false;
    bool placed = false, dragging = false;
    int x = 0, y = 0, dragX = 0, dragY = 0;
    int target = 0, selected = 0, mapScroll = 0;
    DWORD lastQuery = 0, opened = 0, sent = 0;
    PartyFinder::Request request; // Filters, the listing being written and the next action
    PartyFinder::Result data;
};
FinderState finder;
using HudPanel::portraits;
void QueryFinder(int action, int page);
void FlushFinder();
bool panel = false;
int panelX = -1, panelY = -1;
bool dragging = false;
int dragOffsetX = 0, dragOffsetY = 0;
int tab = 0, profileID = 0;
const char* status = "Ready";
using TimePacket = AutoPlayTimePacket;
Allowance allowance;
unsigned serial = 0;
bool passSeen = false;

void RequestTime(int mode)
{
    auto packet = allowance.Request(mode, TICKCOUNT, ++serial);
    if (SOCKETG && SOCKETG->bConnected)
        SENDPACKETG(reinterpret_cast<Packet*>(&packet), TRUE);
}

// Seconds left on this character's Auto Play item, shown beside the buffs.
unsigned PassLeft()
{
    const auto* timer = ITEM_TIMER(ITEMTIMERTYPE_AutoPlay);
    return timer ? timer->dwTimeLeft : 0;
}

// The free daily hour gets the same icon as the item. A negative balance is not a time.
void ShowFreeTime()
{
    const int left = max(0, allowance.Remaining(TICKCOUNT));
    ITEMTIMERHANDLER->ShowFreeAutoPlay((left + 999) / 1000, TimePacket::DailyMs / 1000);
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
        (!config.bosses && !(QuestNavigator::Pathing() && QuestNavigator::Hunts(unit)) && (unit.sCharacterData.bExclusiveBoss || unit.sCharacterData.sMonsterClass == EMonsterClass::Boss)))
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
            if (const int monster = QuestNavigator::TrialMonster()) result.push_back({nullptr, monster});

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

// With auto pathing only the monsters of the tracked quest count. New monsters keep appearing, so the
// character walks on when others attack. It only fights back when it cannot move or its health is low.
UnitData* QuestTarget(DWORD now)
{
    const bool hurt = session.hurt && now - session.hurt < 4000 &&
        (now - session.settled > 3000 || NeedsPotion(CHARACTERGAME->GetCurrentHP(), UNITDATA->GetMaxHealth(), 35));
    const int reach = max(100, int(UNITDATA->sCharacterData.iAttackRange));
    std::vector<std::pair<int, UnitData*>> quest;
    UnitData* attacker = nullptr;
    int nearest = 250 * 250;
    for (int i = 0; i < MAX_UNITS; ++i)
    {
        auto& unit = UNITGAME->pcaUnitData[i];
        if (!Monster(unit) || (unit.iID == session.skipped && now - session.skipTime < 15000)) continue;
        if (unit.iID == session.target) return &unit;
        const int distance = DistanceSquared(UNITDATA->sPosition, unit.sPosition);
        if (QuestNavigator::Hunts(unit)) quest.push_back({distance, &unit});
        else if (hurt && distance < nearest)
        {
            nearest = distance;
            attacker = &unit;
        }
    }
    std::sort(quest.begin(), quest.end());
    if (quest.size() > 3) quest.resize(3);
    // The engine walks to a target in a straight line. Auto pathing goes around walls first.
    for (const auto& [distance, unit] : quest)
        if (distance <= reach * reach || AutoWalk::Direct(unit->sPosition)) return unit;
    return attacker;
}

UnitData* Target(DWORD now)
{
    if (QuestNavigator::Pathing()) return QuestTarget(now);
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
    const auto& traits = ProfileOf(skill).traits;
    const auto& self = UNITDATA->sPosition;
    const bool line = traits.width > 0;
    int range = traits.radius;
    if (line)
    {
        if (traits.range) range = traits.range;
        else if (traits.addRange) range = UNITDATA->sCharacterData.iAttackRange + traits.addRange;
    }
    else if (StrikesAroundCaster(skill)) // Includes bonuses from masteries.
        range = max(range, SKILLMANAGERHANDLER->GetSkillRange(&skill) >> 8);
    if (range > 4096) return 0;
    // A skill without a size counts the crowd around the target.
    const bool sized = range > 0;
    // Sword of Justice and Spiritual Flare only have a size of 1 in SkillData.
    if (range < 20) range = 100;
    const auto& center = line || (sized && StrikesAroundCaster(skill)) ? self : target.sPosition;
    if (DistanceSquared(center, target.sPosition) > range * range) return 0;
    int count = 0;
    for (int i = 0; i < MAX_UNITS; ++i)
    {
        auto& unit = UNITGAME->pcaUnitData[i];
        if (Monster(unit) && (line ? InLine(self, target.sPosition, unit.sPosition, range, traits.width) :
            DistanceSquared(center, unit.sPosition) <= range * range))
            if (++count >= config.threshold) break;
    }
    return count;
}

bool Ready(Skill* skill)
{
    if (!skill || !skill->UseSkillFlag) return false;
    if (skill->iID == SKILLID_WizardTrance && !WIZARDTRANCEHANDLER->HasRequiredEquipment())
        return false;
    const auto& info = skill->sSkillInfo;
    int level = skill->iLevel - 1;
    if (info.dwUseManaPointer && CHARACTERGAME->GetCurrentMP() < ((int*)info.dwUseManaPointer)[level])
        return false;
    if (CHARACTERGAME->GetCurrentSP() < info.iaSkillUseStamina[0] + level * info.iaSkillUseStamina[1])
        return false;
    return SKILLMANAGERHANDLER->CanUseSkill(skill) && Engine::Available(skill);
}

bool Swinging()
{
    const auto type = UNITDATA->psModelAnimation->iType;
    return type == ANIMATIONTYPE_Attack || type == ANIMATIONTYPE_Skill;
}

// Cast on the spot, the same way as a right click on the ground.
void CastHere(Skill* skill, UnitData* target)
{
    auto hover = UNITDATA_HOVER;
    auto right = USESKILLS.pRightSkill;
    SELECTED_MOUSE_BUTTON = 2;
    UNITDATA_HOVER = nullptr;
    USESKILLS.pRightSkill = skill;
    if (target) UNITDATA->pcTarget = target;
    OpenPlaySkill(skill);
    // With the nearest target setting on, some skills only pick a monster here
    // and leave the attack to the mouse button.
    if (target && UNITDATA_HOVER) PlaySkillAttack(skill, target);
    USESKILLS.pRightSkill = right;
    UNITDATA_HOVER = hover;
    if (target) CHARACTERGAME->CancelAttack();
    SELECTED_MOUSE_BUTTON = 0;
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

    // Skills that deal no damage would keep the monster alive, so attacks go in between.
    Skill* current = session.skill;
    if (current && !ProfileOf(*current).traits.damage)
    {
        const bool casting = UNITDATA->psModelAnimation->iType == ANIMATIONTYPE_Skill && Engine::UsedSkill() == current;
        if (casting) session.rests[current->iID] = { now, 5000 };
        // The game can refuse a skill, for example against the wrong kind of monster.
        else if (now - session.skillSince > 4000) session.rests[current->iID] = { now, 8000 };
    }

    // Auto falls back to the next strongest skill while the best one lacks mana or its weapon.
    Skill* next = nullptr;
    const char* chosen = "Basic attack";
    for (Role role : { Area, Single })
    {
        Skill* skill = config.Selected(role, Ready);
        if (!Ready(skill)) continue;
        const auto rest = session.rests.find(skill->iID);
        if (rest != session.rests.end() && now - rest->second.since < rest->second.time) continue;
        // In the single slot an area skill only has to reach the target.
        if ((role == Area || UseOf(*skill) != SkillUse::Single) &&
            CountHits(*skill, target) < (role == Area ? config.threshold : 1)) continue;
        const char* action = role == Area ? "Area attack" : "Single target";
        if (!CastOnSpot(*skill))
        {
            next = skill;
            chosen = action;
            break;
        }
        if (session.lastCast && now - session.lastCast < 1000) continue;
        if (Swinging())
        {
            // Finish this swing without starting another, then cast.
            CHARACTERGAME->CancelAttack();
            AUTOATTACKMODE = FALSE;
            return;
        }
        const auto& traits = ProfileOf(*skill).traits;
        Release();
        session.target = target.iID;
        CastHere(skill, traits.damage || traits.debuff ? &target : nullptr);
        // Attack between stuns, slows and heals, and after a cast the game refused.
        session.lastCast = now;
        const bool cast = Swinging() || UNITDATA->eNextMotionCode == ANIMATIONTYPE_Skill;
        session.rests[skill->iID] = { now, DWORD(!cast ? 8000 : traits.debuff || !traits.damage ? 5000 : 1000) };
        status = action;
        return;
    }
    if (next != current) session.skillSince = now;
    session.skill = next;
    status = chosen;
    // Opening a window can interrupt the native trace without clearing focus.
    if (UNITDATA_FOCUSED != &target || !FOLLOWMODE_ACTION || !CANATTACK)
        Engine::Trace(&target, nullptr);
    SELECTED_MOUSE_BUTTON = session.skill ? 2 : 0;
    AUTOATTACKMODE = TRUE;
}

bool Drinking()
{
    return UNITDATA->psModelAnimation->iType == ANIMATIONTYPE_Potion || UNITDATA->eNextMotionCode == ANIMATIONTYPE_Potion;
}

bool Drink(DWORD now)
{
    if (Drinking()) return true;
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

// Some buffs run under a timer of their own, which keeps the skill it came from.
bool BuffActive(DWORD id)
{
    if (SKILLMANAGERHANDLER->IsActiveBuff(id)) return true;
    const Skill* timers = TIMERSKILLHANDLER->GetPointerSkillTimer();
    for (int i = 0; i < TIMERSKILLHANDLER->GetArraySize(); ++i)
        if (timers[i].iFlag && (timers[i].iID == id || DWORD(timers[i].sSkillInfo.eSkillID) == id)) return true;
    return false;
}

// Without this, two enabled buffs that cancel each other are recast forever.
bool RivalActive(DWORD id)
{
    return RivalOn(iaSkillReplaceTimer, int(id), [](int other) {
        return config.BuffPosition(other) >= 0 && TIMERSKILLHANDLER->FindSkillTimer(DWORD(other));
    });
}

bool Rebuff(DWORD now)
{
    if (session.lastBuff && now - session.lastBuff < 1500) return false;
    for (int slot = 0; slot < MaxBuffSlots; ++slot)
    {
        Skill* buff = config.SelectedBuff(slot);
        if (!buff || BuffActive(buff->iID) || RivalActive(buff->iID) ||
            !Ready(buff))
            continue;
        auto& attempt = session.lastBuffAttempt[buff->iID];
        if (attempt && now - attempt < 8000) continue;
        Release();
        session.lastBuff = now;
        attempt = now;
        CastHere(buff, nullptr);
        // FormatString reuses its buffer, so keep a copy for the panel.
        static char casting[64];
        sprintf_s(casting, "Casting %.31s", buff->szName);
        status = casting;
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
                const int cells = CrystalStack::Covered(page ? TEMPINVENTORYITEMS : INVENTORYITEMS, i) ? 0 :
                    ((item.iWidth + 21) / 22) * ((item.iHeight + 21) / 22);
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
        // Another crystal can still fit on a stack.
        if ((!room && id.ToItemType() != ITEMTYPE_MonsterCrystal) || remaining <= 0) return false;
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
        // Auto pathing moves on instead of pushing against a wall.
        if (distance > 100 * 100 && QuestNavigator::Pathing() && !AutoWalk::Direct(item.sPosition))
        {
            session.retry[i] = now;
            continue;
        }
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
bool Hunting() { return session.running && !session.manualWalk; }
bool ManualWalk() { return session.manualWalk; }

bool Busy()
{
    if (!session.running || !InWorld()) return false;
    const auto acts = [](int type)
    {
        return type == ANIMATIONTYPE_Attack || type == ANIMATIONTYPE_Skill || type == ANIMATIONTYPE_Potion;
    };
    return session.manualWalk || session.target || session.drop >= 0 ||
        acts(UNITDATA->psModelAnimation->iType) || acts(UNITDATA->eNextMotionCode);
}

bool Unavailable()
{
    return InWorld() && CHARACTERGAME->GetCurrentHP() > 0 && BlockReason();
}

void Begin()
{
    if (!session.running && !BlockReason()) Start();
}

void Finish(const char* reason) { Stop(reason); }
bool NextQuest() { return config.nextQuest != 0; }
bool HandIn() { return config.handIn != 0; }

void ReceiveTime(const AutoPlayTimePacket& reply)
{
    if (!allowance.Receive(reply, TICKCOUNT)) return;
    if (session.running && !session.manualWalk && !allowance.granted)
        Stop(allowance.balance == 0 ? "Free hour used. Resets at 00:00 server time" :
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
    if (const auto* stack = CrystalStack::Find(TEMPINVENTORYITEMS, incoming))
    {
        result.position = stack->sPosition;
        return result;
    }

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
    return allowance.Active(TICKCOUNT) && FitsOtherPage(item);
}

bool BagBusy() { return InventoryBusy(); }

bool DrinkPotion(ItemData* potion)
{
    if (!potion || !potion->bValid || potion->sItem.iPotionCount <= 0 || Drinking() || !Engine::BeginPotion()) return false;
    Engine::Potion() = potion;
    return true;
}

bool FitsOtherPage(ItemData* item)
{
    return item && !InventoryBusy() && OtherPageSpace(*item).slot;
}

bool PlaceOnOtherPage(ItemData* item)
{
    if (!placingPickup || !item || !item->bValid || InventoryBusy()) return false;
    if (StoreOnOtherPage(item)) return true;
    // A player may have switched pages or filled a gap while the reply was in flight.
    if (!OtherPageSpace(*item).slot && session.running && item->sBaseItemID.ToInt() == session.dropID)
        session.rejectedLayout[session.dropID] = LootCapacity().layout;
    return false;
}

bool StoreOnOtherPage(ItemData* item)
{
    if (!item || !item->bValid || InventoryBusy()) return false;
    auto space = OtherPageSpace(*item);
    if (!space.slot) return false;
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
        if (!row.id || row.count < 1 || row.count > PartyFinder::Members || row.title[31] || row.note[119]) return;
        for (int k = 0; k < row.count; ++k)
            if (row.members[k].job < 1 || row.members[k].job >= _countof(portraits) || row.members[k].name[31]) return;
    }
    finder.data = result;
    finder.received = true;
    if (!finder.pending) finder.request.page = result.page;
    // Keep the chosen party while it is on this page, otherwise show the first one.
    for (const auto& row : result.rows)
        if (row.id && row.id == finder.selected) return;
    finder.selected = result.rows[0].id;
}

void LeaveWorld()
{
    Stop("Disconnected");
    allowance = Allowance{};
    finder = FinderState{};
    HudPanel::ReleaseArt();
    for (auto& portrait : portraits)
    {
        if (portrait) UI::ImageLoader::DeleteImage(portrait);
        portrait = nullptr;
    }
    for (auto& icon : skillIcons) UI::ImageLoader::DeleteImage(icon.second);
    skillIcons.clear();
    skillProfiles.clear();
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
    // Auto pathing can lead through a portal. The next map takes a moment to load.
    if (session.running && QuestNavigator::Pathing() && !InWorld() && Game::GetGameMode() == GAMEMODE_InGame &&
        UNITDATA && UNITDATA->iID == session.player)
    {
        if (!session.loading) session.loading = TICKCOUNT;
        if (TICKCOUNT - session.loading < 10000) return;
    }
    session.loading = 0;
    if (!InWorld() || profileID != UNITDATA->iID)
    {
        Stop("Character changed");
        finder = FinderState{};
        allowance = Allowance{};
        passSeen = false;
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
    FlushFinder();
    ShowFreeTime();
    if (!session.running)
    {
        // Using, cancelling or running out of the item changes the time at once.
        const bool pass = PassLeft() != 0;
        if (SOCKETG && SOCKETG->bConnected && (pass != passSeen || allowance.RefreshIdle(TICKCOUNT)))
        {
            passSeen = pass;
            RequestTime(TimePacket::Query);
        }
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
    const bool pathing = QuestNavigator::Pathing();
    if (session.map != MAP_ID && pathing)
    {
        Release();
        session.map = MAP_ID;
        session.origin = UNITDATA->sPosition;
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
        Stop(allowance.Remaining(clockNow) == 0 ? "Free hour used. Resets at 00:00 server time" :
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
    const int hp = CHARACTERGAME->GetCurrentHP();
    if (hp < session.hp) session.hurt = now;
    session.hp = hp;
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

    if (pathing)
    {
        // The hunting area moves along and only holds still during a fight.
        session.returning = false;
        const int left = DistanceSquared(UNITDATA->sPosition, session.origin);
        if ((session.target || session.drop >= 0) && left > config.radius * config.radius) Release();
        if (!session.target && session.drop < 0) session.origin = UNITDATA->sPosition;
        if (session.target || session.drop >= 0 || DistanceSquared(UNITDATA->sPosition, session.spot) > 40 * 40)
        {
            session.spot = UNITDATA->sPosition;
            session.settled = now;
        }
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
    else if (home > 48 * 48 && !pathing) ReturnHome(now, home);
    else
    {
        if (session.target) Release();
        status = pathing ? "Following the quest" : "Waiting for monsters";
    }
}

namespace
{
enum PanelTab { CombatTab, PotionsTab, LootTab, PartyTab, QuestsTab, SessionTab };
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
using namespace HudPanel;
Rectangle2D Badge() { return Rectangle2D(RESOLUTION_WIDTH - 204, 8, 128, 42); }
#include "PartyFinder.inl"

Rectangle2D ShopBadge() { return {FinderBadge().iX - 50, FinderBadge().iY, 42, 42}; }

void DrawShopBadge()
{
    const auto b = ShopBadge();
    const bool open = COINHANDLER->GetWindow()->IsOpen();
    BadgePlate(b, open ? mint : gold, 0xFF906130);
    if (!DrawArt(ShopIcon, b.iX+3, b.iY+3)) Label(b, "PS", gold, true, true);
    if (Hover(b) && !open && !finder.open && !panel)
    {
        Rectangle2D info(b.iX-40,b.iY+46,122,26);
        Fill(info, 0xF0101E2B);
        Label(info, "Premium Shop", gold, true);
    }
}

// At 1024 pixels wide the menu of the target bar reaches the shop icon, so the Dex takes the row below.
Rectangle2D DexBadge()
{
    const auto next = ShopBadge();
    if (RESOLUTION_WIDTH < 1200) return {FinderBadge().iX, next.iY + 50, 42, 42};
    return {next.iX - 50, next.iY, 42, 42};
}

void DrawDexBadge()
{
    const auto b = DexBadge();
    BadgePlate(b, Dex::IsOpen() ? mint : gold, 0xFF906130);
    if (!DrawArt(DexIcon, b.iX+3, b.iY+3)) Label(b, "DX", gold, true, true);
    if (Hover(b) && !Dex::IsOpen() && !finder.open && !panel)
    {
        Rectangle2D info(b.iX-4,b.iY+46,50,26);
        Fill(info, 0xF0101E2B);
        Label(info, "Dex", gold, true);
    }
}

Rectangle2D MarketBadge() { return {DexBadge().iX - 50, DexBadge().iY, 42, 42}; }

void DrawMarketBadge()
{
    const auto b = MarketBadge();
    const bool town = Market::InTown();
    BadgePlate(b, Market::IsOpen() ? mint : town ? gold : 0xFF969696, town ? 0xFF906130 : 0xFF626262);
    if (!DrawArt(MarketIcon, b.iX+3, b.iY+3, town ? 0xFFFFFFFF : 0xFF6A6A6A)) Label(b, "MK", town ? gold : 0xFF969696, true, true);
    if (Hover(b) && !Market::IsOpen() && !finder.open && !panel)
    {
        const int width = town ? 70 : 216;
        Rectangle2D info(b.iX + 21 - width / 2, b.iY + 46, width, 26);
        Fill(info, 0xF0101E2B);
        Label(info, town ? "Market" : "Market: Ricarten and Pillai only", town ? gold : pale, true);
    }
}

void ToggleShop()
{
    ClosePanels();
    if (COINHANDLER->GetWindow()->IsOpen())
    {
        COINHANDLER->GetWindow()->Close();
        return;
    }
    // The shop closes itself while one of these is open.
    if (WINDOW_ISOPEN_WAREHOUSE || WINDOW_ISOPEN_NPC_SHOP || WINDOW_ISOPEN_PERSONALSHOP_OTHERS || WINDOW_ISOPEN_TRADE)
    {
        TITLEBOX("Close the other shop, trade or warehouse first");
        return;
    }
    static DWORD asked = 0;
    if (asked && TICKCOUNT - asked < 1000) return;
    asked = TICKCOUNT;
    SocialWindow::Close();
    COINHANDLER->OpenCoinShopNPC();
}

#include "AutoPlayPanel.inl"

bool capture = false;
}

void OnMouseMove(CMouse* mouse)
{
    if (!dragging || !panel || !mouse) return;
    const auto* position = MOUSEHANDLER->GetPosition();
    if (!position) return;
    panelX = position->iX - dragOffsetX;
    panelY = position->iY - dragOffsetY;
    KeepVisible(panelX, panelY, Width, Height);
}

void Render()
{
    UpdateHeld();
    if (!InWorld() || !profileID || MESSAGEBOX->IsOpen()) return;
    auto b = Badge();
    const bool exhausted = allowance.Remaining(TICKCOUNT) == 0;
    const DWORD accent = exhausted ? 0xFF969696 : session.manualWalk ? 0xFFFFCC73 : session.running ? mint : gold;
    const DWORD brass = exhausted ? 0xFF626262 : 0xFF906130;
    BadgePlate(b, accent, brass);
    Fill({b.iX+41,b.iY+6,1,b.iHeight-12}, brass);
    DrawMarketBadge();
    DrawDexBadge();
    DrawFinderBadge();
    DrawShopBadge();
    if (!DrawArt(session.manualWalk ? WalkIcon : HuntIcon, b.iX+4, b.iY+3, exhausted ? 0xFF7A7A7A : 0xFFFFFFFF))
        Label({b.iX+3,b.iY,35,b.iHeight}, ">", accent, true, true);
    Label({b.iX+38,b.iY+11,86,19}, session.manualWalk ? "WALK" :
        session.running ? "HUNTING" : "AUTO PLAY", accent, true);
    if (finder.open) { FinderPanel(false); return; }
    if (panel) DrawPanel();
}

void ClosePanels()
{
    panel = dragging = finder.open = finder.mapList = false;
    Dex::Close();
    Market::Hide();
}

void OpenFinder()
{
    SocialWindow::Close();
    Dex::Close();
    Market::Hide();
    panel = dragging = false;
    finder.open = true;
    finder.opened = TICKCOUNT;
    finder.received = false;
    finder.data = PartyFinder::Result{};
    finder.editing = finder.mapList = false;
    QueryFinder(PartyFinder::Browse, 0);
}

bool OnMouseClick(CMouse* mouse)
{
    auto event = mouse->GetEvent();
    if (event == EMouseEvent::ClickUpL && capture) { capture = false; dragging = false; return true; }
    if (!InWorld() || !profileID || INPUTBOX->IsOpen()) return false;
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
            if (finder.open) ClosePanels();
            else OpenFinder();
        }
        return true;
    }
    if (showControls && Hover(ShopBadge()) && !(panel && Hover(Panel())))
    {
        if (left)
        {
            capture = true;
            ToggleShop();
        }
        return true;
    }
    if (showControls && Hover(DexBadge()) && !(panel && Hover(Panel())))
    {
        if (left)
        {
            capture = true;
            Dex::Toggle();
        }
        return true;
    }
    if (showControls && Hover(MarketBadge()) && !(panel && Hover(Panel())))
    {
        if (left)
        {
            capture = true;
            Market::Toggle();
        }
        return true;
    }
    if (showControls && Hover(Badge()) && !(panel && Hover(Panel())))
    {
        if (left)
        {
            finder.open = false;
            SocialWindow::Close();
            Dex::Close();
            Market::Hide();
            panel = !panel;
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
            ClickPanel(r);
        }
        return true;
    }
    if (left || event == EMouseEvent::ClickDownR)
        panel = false;
    return false;
}

bool OnMouseScroll(CMouse* mouse)
{
    if (!finder.open || !InWorld() || !profileID || MESSAGEBOX->IsOpen() || !Hover(FinderBox())) return false;
    ScrollFinder(mouse->GetDistance());
    return true;
}

bool OnKeyPress(CKeyboard* keyboard)
{
    if (keyboard->GetEvent() != EKeyboardEvent::KeyDown || INPUTBOX->IsOpen()) return false;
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
