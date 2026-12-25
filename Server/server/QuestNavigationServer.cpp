#include "stdafx.h"
#include "QuestNavigationServer.h"
#include "../../shared/MorionPromotion.h"
#include <map>

namespace QuestNavigation
{
namespace
{
    struct Quest
    {
        int map, conclusion;
        std::vector<int> monsters;
        std::vector<std::string> items;
    };

    struct Position
    {
        int npc, map, x, z;
        std::string name;
    };

    std::map<int, Quest> quests;
    std::vector<Position> npcs;
    std::multimap<std::string, int> droppedBy; // quest item code, monster
    DWORD loaded = 0;

    // Codes are separated by commas. Unused columns can hold the text NULL.
    std::vector<std::string> Codes(const char* text)
    {
        std::vector<std::string> codes;
        for (auto code : split(text, ','))
        {
            code.erase(std::remove(code.begin(), code.end(), ' '), code.end());
            std::transform(code.begin(), code.end(), code.begin(), [](char c) { return char(tolower((unsigned char)c)); });
            if (!code.empty() && code != "null") codes.push_back(code);
        }
        return codes;
    }

    // Read again now and then, because quests and NPCs can be edited while the server runs.
    // Prepare() refuses queries with a quote mark. GetData() turns NULL text into an empty string.
    void Load()
    {
        if (loaded && TICKCOUNT - loaded < 5 * 60 * 1000) return;
        loaded = TICKCOUNT;
        auto db = SQLCONNECTION(DATABASEID_GameDB_Npc);
        if (!db || !db->Open()) return;
        if (db->Prepare("SELECT ID, ISNULL(TRY_CAST(MapID AS int), -1), ConclusionNPCID, MonsterID, RequiredItems FROM QuestList") && db->Execute())
        {
            quests.clear();
            while (db->Fetch())
            {
                int id = 0;
                Quest quest{-1, 0};
                char monsters[65] = {}, items[129] = {};
                db->GetData(1, PARAMTYPE_Integer, &id);
                db->GetData(2, PARAMTYPE_Integer, &quest.map);
                db->GetData(3, PARAMTYPE_Integer, &quest.conclusion);
                db->GetData(4, PARAMTYPE_String, monsters, _countof(monsters));
                db->GetData(5, PARAMTYPE_String, items, _countof(items));
                for (const auto& code : Codes(monsters)) quest.monsters.push_back(atoi(code.c_str()));
                quest.items = Codes(items);
                quests[id] = quest;
            }
        }
        db->Close();
        if (!db->Open()) return;
        if (db->Prepare("SELECT M.IDNPC, M.Stage, M.X, M.Z, N.Name FROM MapNPC AS M INNER JOIN NPCList AS N ON N.ID = M.IDNPC "
            "WHERE M.Enabled = 1 AND M.OnlyGM = 0") && db->Execute())
        {
            npcs.clear();
            while (db->Fetch())
            {
                Position npc{};
                char name[65] = {};
                db->GetData(1, PARAMTYPE_Integer, &npc.npc);
                db->GetData(2, PARAMTYPE_Integer, &npc.map);
                db->GetData(3, PARAMTYPE_Integer, &npc.x);
                db->GetData(4, PARAMTYPE_Integer, &npc.z);
                db->GetData(5, PARAMTYPE_String, name, _countof(name));
                npc.name = name;
                npcs.push_back(npc);
            }
        }
        db->Close();
        if (!db->Open()) return;
        if (db->Prepare("SELECT MonsterID, QuestItemDrop FROM MonsterList WHERE QuestItemDrop IS NOT NULL") && db->Execute())
        {
            droppedBy.clear();
            while (db->Fetch())
            {
                int monster = 0;
                char item[51] = {};
                db->GetData(1, PARAMTYPE_Integer, &monster);
                db->GetData(2, PARAMTYPE_String, item, _countof(item));
                for (const auto& code : Codes(item)) droppedBy.insert({code, monster});
            }
        }
        db->Close();
    }

    void AddNpc(Result& result, Role role, int id)
    {
        for (const auto& npc : npcs)
        {
            if (npc.npc != id || result.npcs == MaxNpcs) continue;
            auto& entry = result.npc[result.npcs++];
            entry.role = role;
            entry.map = npc.map;
            entry.x = npc.x;
            entry.z = npc.z;
            strncpy_s(entry.name, npc.name.c_str(), _TRUNCATE);
        }
    }

    void AddHunt(Result& result, Map& map, int id, int monster, int item, const Point3D* fixed)
    {
        if (result.hunts == MaxHunts) return;
        for (int i = 0; i < result.hunts; ++i)
            if (result.hunt[i].monster == monster && result.hunt[i].item == item && result.hunt[i].map == id) return;
        auto& hunt = result.hunt[result.hunts++];
        hunt.monster = monster;
        hunt.item = short(item);
        hunt.map = short(id);
        hunt.first = short(result.points);
        hunt.count = 0;
        if (fixed)
        {
            if (result.points == MaxPoints) return;
            result.point[result.points++] = {fixed->iX >> 8, fixed->iZ >> 8};
            hunt.count = 1;
            return;
        }
        int points = 0;
        const Map::SpawnFlag* start = nullptr;
        for (const auto& flag : map.saSpawnFlag)
            if (flag.bActive)
            {
                if (!start) start = &flag;
                ++points;
            }
        if (!start) return;
        // Monsters of the same map share its points.
        for (int i = 0; i + 1 < result.hunts; ++i)
        {
            // A boss with a place of its own does not count.
            const auto& other = result.hunt[i];
            if (other.map == id && other.count == points && result.point[other.first].x == start->iX &&
                result.point[other.first].z == start->iZ)
            {
                hunt.first = result.hunt[i].first;
                hunt.count = result.hunt[i].count;
                return;
            }
        }
        // Without room the client falls back to the middle of the map.
        if (points > MaxPoints - result.points) return;
        for (const auto& flag : map.saSpawnFlag)
            if (flag.bActive) result.point[result.points++] = {flag.iX, flag.iZ};
        hunt.count = short(points);
    }

    // onlyMap = -1 looks on every map.
    void FindMonster(Result& result, int monster, int item, int onlyMap)
    {
        for (int id = 0; id < NUM_MAPS; ++id)
        {
            if (onlyMap >= 0 && id != onlyMap) continue;
            Map& map = MAPSDATA[id];
            if (!map.pcBaseMap) continue;
            const auto& spawns = map.sSpawnSetting;
            if (!monster)
            {
                if (onlyMap >= 0 && spawns.iTotalMonsters) AddHunt(result, map, id, 0, item, nullptr);
                continue;
            }
            for (UINT i = 0; i < spawns.iTotalMonsters && i < MAX_MONSTERINMAP; ++i)
                if (spawns.saMonster[i].cd && spawns.saMonster[i].cd->iUniqueMonsterID == monster)
                    AddHunt(result, map, id, monster, item, nullptr);
            for (int i = 0; i < spawns.iTotalBosses && i < MAX_BOSSINMAP; ++i)
            {
                const auto& boss = spawns.saBoss[i];
                Point3D position{};
                const bool fixed = boss.cdBoss && MAPSERVER->SetBossPosition(&map, boss.cdBoss, &position);
                if ((boss.cdBoss && boss.cdBoss->iUniqueMonsterID == monster) ||
                    (boss.cdMinion && boss.cdMinion->iUniqueMonsterID == monster))
                    AddHunt(result, map, id, monster, item, fixed ? &position : nullptr);
            }
        }
    }
}

void Handle(User* user, const Request& request)
{
    if (!QUESTSERVER->IsActiveQuest(user, request.quest)) return;
    Load();
    Result result;
    result.quest = request.quest;
    result.monster = request.monster;
    const auto found = quests.find(request.quest);
    if (found != quests.end())
    {
        const auto& quest = found->second;
        AddNpc(result, HandIn, quest.conclusion);
        if (MorionPromotion::Delivery(request.quest)) AddNpc(result, Craft, NPCID_ARCANE_MORIPH);
        for (int monster : quest.monsters) FindMonster(result, monster, -1, quest.map);
        for (size_t i = 0; i < quest.items.size(); ++i)
        {
            const auto drops = droppedBy.equal_range(quest.items[i]);
            for (auto drop = drops.first; drop != drops.second; ++drop)
                FindMonster(result, drop->second, int(i), -1);
        }
    }
    if (request.monster > 0) FindMonster(result, request.monster, -1, -1);
    result.length = static_cast<unsigned short>(result.Size());
    SENDPACKET(user, &result, TRUE);
}
}
