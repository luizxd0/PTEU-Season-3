#include "stdafx.h"
#include "DexServer.h"
#include <algorithm>
#include <map>
#include <set>

namespace Dex
{
namespace
{
    // What the game contains, built from the tables the server already uses.
    struct Catalog
    {
        std::vector<Link> links;
        std::vector<Npc> npcs;
        std::vector<Monster> monsters;
        std::vector<Item> items;
        std::map<int, std::string> maps, names;              // listed maps, listed monsters
        std::map<int, bool> loot;                            // monsters that drop something where they live
        std::map<unsigned, std::vector<Source>> sources;     // item, monsters
    };

    Catalog catalog;
    DWORD built = 0;

    typedef std::pair<short, short> Key; // kind, id

    // User slots are reused after a logout, so a record belongs to one character.
    struct Record
    {
        int character = 0;
        bool loaded = false;
        DWORD tried = 0, saved = 0, second = 0;
        int requests = 0, map = -1;
        std::map<Key, int> found, pending;
    };

    std::map<User*, Record> records;

    bool Listed(int map)
    {
        // The GM room and the quest arenas are not places to discover.
        return map >= 0 && map < NUM_MAPS && map != MAPID_ChessRoom && map != MAPID_QuestArena && map != MAPID_T5QuestArena;
    }

    // Nothing falls to the ground in these, whatever the drop table says.
    bool NoLoot(int map) { return map == MAPID_Bellatra || map == MAPID_BlessCastle; }

    void AddLink(int map, const CharacterData* monster, short flag)
    {
        if (!monster || monster->iUniqueMonsterID <= 0) return;
        const short id = short(monster->iUniqueMonsterID);
        if (!NoLoot(map)) catalog.loot[id] = true;
        for (auto& link : catalog.links)
            if (link.map == map && link.monster == id) { link.flags |= flag; return; }
        catalog.links.push_back({short(map), id, flag});
        if (!catalog.names.insert({id, monster->szName}).second) return;
        Monster entry{};
        entry.id = id;
        entry.level = short(monster->iLevel);
        entry.boss = monster->sMonsterClass == EMonsterClass::Boss;
        strncpy_s(entry.name, monster->szName, _TRUNCATE);
        strncpy_s(entry.model, monster->Monster.szBodyModel, _TRUNCATE);
        catalog.monsters.push_back(entry);
    }

    // Prepare() refuses queries with a quote mark. GetData() turns NULL text into an empty string.
    void ReadNpcs()
    {
        auto db = SQLCONNECTION(DATABASEID_GameDB_Npc);
        if (!db || !db->Open()) return;
        if (db->Prepare("SELECT DISTINCT M.Stage, N.ID, N.Name, N.GameFile FROM MapNPC AS M INNER JOIN NPCList AS N "
            "ON N.ID = M.IDNPC WHERE M.Enabled = 1 AND M.OnlyGM = 0 ORDER BY M.Stage, N.Name") && db->Execute())
            while (db->Fetch())
            {
                int map = -1;
                Npc npc{};
                char name[65] = {}, model[129] = {};
                db->GetData(1, PARAMTYPE_Integer, &map);
                db->GetData(2, PARAMTYPE_Integer, &npc.id);
                db->GetData(3, PARAMTYPE_String, name, _countof(name));
                db->GetData(4, PARAMTYPE_String, model, _countof(model));
                if (!Listed(map) || !name[0]) continue;
                npc.map = short(map);
                strncpy_s(npc.name, name, _TRUNCATE);
                strncpy_s(npc.model, model, _TRUNCATE);
                catalog.npcs.push_back(npc);
                catalog.maps[map] = "";
            }
        db->Close();
    }

    // Drops of one monster. The chance is for a whole kill, which rolls several times.
    std::vector<Drop> Loot(int monster, MonsterCard* card)
    {
        std::map<unsigned, float> share;
        float gold = 0;
        const auto* info = UNITINFODATA->GetUnitInfoByMonsterID(monster);
        const int rolls = info ? info->iNumDrops : 0;
        if (rolls > 0 && catalog.loot.count(monster))
            LOOTSERVER->ReadDrops(monster, [&](float part, unsigned code, int low, int high)
            {
                if (code)
                {
                    share[code] += part;
                    return;
                }
                if (card && gold == 0) { card->goldMin = low; card->goldMax = high; }
                else if (card) { card->goldMin = min(card->goldMin, low); card->goldMax = max(card->goldMax, high); }
                gold += part;
            });
        const auto perKill = [&](float part) { return 100.0f * (1.0f - powf(1.0f - min(part, 1.0f), float(rolls))); };
        if (card) card->goldChance = perKill(gold);
        std::vector<Drop> drops;
        for (const auto& entry : share) drops.push_back({entry.first, perKill(entry.second)});
        if (info && info->iQuestItemID && !share.count(info->iQuestItemID)) drops.push_back({unsigned(info->iQuestItemID), -1});
        std::stable_sort(drops.begin(), drops.end(), [](const Drop& a, const Drop& b) { return a.chance > b.chance; });
        return drops;
    }

    // Read again now and then, because tables can be edited while the server runs.
    void Build()
    {
        if (built && TICKCOUNT - built < 10 * 60 * 1000) return;
        built = max(DWORD(1), DWORD(TICKCOUNT));
        catalog = Catalog();
        ReadNpcs();
        for (int id = 0; id < NUM_MAPS; ++id)
        {
            Map& map = MAPSDATA[id];
            if (!map.pcBaseMap || !Listed(id)) continue;
            const auto& spawns = map.sSpawnSetting;
            for (UINT i = 0; i < spawns.iTotalMonsters && i < MAX_MONSTERINMAP; ++i) AddLink(id, spawns.saMonster[i].cd, 0);
            for (int i = 0; i < spawns.iTotalBosses && i < MAX_BOSSINMAP; ++i)
            {
                AddLink(id, spawns.saBoss[i].cdBoss, Boss);
                AddLink(id, spawns.saBoss[i].cdMinion, Minion);
            }
        }
        for (const auto& link : catalog.links) catalog.maps[link.map] = "";
        for (auto& map : catalog.maps) map.second = pszaMapsName[map.first];
        std::sort(catalog.monsters.begin(), catalog.monsters.end(), [](const Monster& a, const Monster& b)
            { return a.level != b.level ? a.level < b.level : a.id < b.id; });
        for (const auto& monster : catalog.monsters)
            for (const auto& drop : Loot(monster.id, nullptr)) catalog.sources[drop.code].push_back({monster.id, 0, drop.chance});
        for (auto& entry : catalog.sources)
            std::stable_sort(entry.second.begin(), entry.second.end(),
                [](const Source& a, const Source& b) { return a.chance > b.chance; });

        auto* table = *(DefinitionItem**)0x07A9EB10;
        std::map<unsigned, bool> seen;
        for (UINT i = 0; table && i < NUM_ITEMS; ++i)
        {
            auto& item = table[i].sItem;
            const unsigned code = item.sItemID.ToItemID();
            if (!code || !item.szItemName[0] || (code & 0xFFFF0000) == ITEMTYPE_GoldAndExp || !seen.insert({code, true}).second) continue;
            Item entry{};
            entry.code = code;
            entry.level = short(item.iLevel);
            const auto found = catalog.sources.find(code);
            entry.sources = found == catalog.sources.end() ? 0 : short(found->second.size());
            strncpy_s(entry.name, item.szItemName, _TRUNCATE);
            catalog.items.push_back(entry);
        }
    }

    // One statement, so a failure never leaves half of a change.
    bool Save(int character, Key key, int amount)
    {
        auto db = SQLCONNECTION(DATABASEID_UserDB_LocalServer_Misc);
        if (!db || !db->Open()) return false;
        int kind = key.first, id = key.second;
        const bool saved = db->Prepare(
            "MERGE dbo.CharacterDex WITH (HOLDLOCK) AS D USING (VALUES (CAST(? AS int), CAST(? AS int), CAST(? AS int), CAST(? AS int))) "
            "AS S (CharacterID, Kind, EntryID, Amount) ON D.CharacterID = S.CharacterID AND D.Kind = S.Kind AND D.EntryID = S.EntryID "
            "WHEN MATCHED THEN UPDATE SET Amount = D.Amount + S.Amount "
            "WHEN NOT MATCHED THEN INSERT (CharacterID, Kind, EntryID, Amount) VALUES (S.CharacterID, S.Kind, S.EntryID, S.Amount);")
            && db->BindParameterInput(1, PARAMTYPE_Integer, &character)
            && db->BindParameterInput(2, PARAMTYPE_Integer, &kind)
            && db->BindParameterInput(3, PARAMTYPE_Integer, &id)
            && db->BindParameterInput(4, PARAMTYPE_Integer, &amount)
            && db->Execute();
        db->Close();
        return saved;
    }

    void Flush(Record& record)
    {
        record.saved = TICKCOUNT;
        for (auto entry = record.pending.begin(); entry != record.pending.end();)
        {
            // Keep the rest for the next time when the database does not answer.
            if (!Save(record.character, entry->first, entry->second)) return;
            entry = record.pending.erase(entry);
        }
    }

    void Load(Record& record)
    {
        if (record.loaded || (record.tried && TICKCOUNT - record.tried < 60 * 1000)) return;
        record.tried = max(DWORD(1), DWORD(TICKCOUNT));
        auto db = SQLCONNECTION(DATABASEID_UserDB_LocalServer_Misc);
        if (!db || !db->Open()) return;
        int character = record.character;
        std::map<Key, int> found;
        if (db->Prepare("SELECT CAST(Kind AS int), EntryID, Amount FROM dbo.CharacterDex WHERE CharacterID = ?")
            && db->BindParameterInput(1, PARAMTYPE_Integer, &character) && db->Execute())
        {
            while (db->Fetch())
            {
                int kind = 0, id = 0, amount = 0;
                db->GetData(1, PARAMTYPE_Integer, &kind);
                db->GetData(2, PARAMTYPE_Integer, &id);
                db->GetData(3, PARAMTYPE_Integer, &amount);
                found[Key(short(kind), short(id))] = amount;
            }
            for (const auto& entry : record.pending) found[entry.first] += entry.second;
            record.found = found;
            record.loaded = true;
        }
        db->Close();
    }

    Record& Get(User* user)
    {
        auto& record = records[user];
        if (record.character != user->iCharacterID)
        {
            if (record.character) Flush(record);
            record = Record();
            record.character = user->iCharacterID;
        }
        Load(record);
        return record;
    }

    void Discover(User* user, Kind kind, int id, const std::string& name)
    {
        auto& record = Get(user);
        const Key key(kind, short(id));
        const bool known = record.found.count(key) != 0;
        if (known && kind == MapKind) return;
        ++record.found[key];
        ++record.pending[key];
        if (known || !record.loaded) return;
        Flush(record);
        CHATSERVER->SendChatEx(user, CHATCOLOR_Notice, "> Dex: %s discovered!", name.c_str());
    }

    void Send(User* user, Reply& reply)
    {
        reply.length = static_cast<unsigned short>(reply.Size());
        SENDPACKET(user, &reply, TRUE);
    }

    template <class T> void SendRows(User* user, const Request& request, const std::vector<T>& rows, Reply& reply)
    {
        const int capacity = Reply::Capacity(request.action), total = int(rows.size());
        reply.action = request.action;
        reply.id = request.id;
        reply.pages = short(max(1, (total + capacity - 1) / capacity));
        if (request.page < 0 || request.page >= reply.pages) return;
        reply.page = request.page;
        const int first = request.page * capacity;
        reply.count = short(min(capacity, total - first));
        if (reply.count > 0) memcpy(reply.Rows<T>(), rows.data() + first, reply.count * sizeof(T));
        Send(user, reply);
    }

    void SendMonster(User* user, const Request& request)
    {
        auto* data = UNITINFODATA->GetCharacterDataByMonsterID(request.id);
        auto* info = UNITINFODATA->GetUnitInfoByMonsterID(request.id);
        if (!data || !info) return;
        Reply reply;
        auto& card = reply.Card<MonsterCard>();
        const auto drops = Loot(request.id, &card);
        card.hp = UNITSERVER->GetMonsterHealthPointDefinition(request.id);
        card.exp = info->iExp;
        card.damageMin = data->iMinDamage;
        card.damageMax = data->iMaxDamage;
        card.attackRating = data->iAttackRating;
        card.defense = data->iDefenseRating;
        card.absorb = data->iAbsorbRating;
        card.block = data->iBlockRating;
        card.type = data->iMonsterType;
        card.nature = info->iNature;
        card.rolls = info->iNumDrops;
        for (int i = 0; i < 8; ++i) card.element[i] = data->sElementalDef[i];
        SendRows(user, request, drops, reply);
    }

    void SendItem(User* user, const Request& request)
    {
        const auto* definition = ITEMSERVER->FindItemDefByCode(request.id);
        if (!definition) return;
        const auto& d = *definition;
        const auto& item = d.sItem;
        Reply reply;
        auto& card = reply.Card<ItemCard>();
        const auto add = [&](StatKind kind, float low, float high)
        {
            if ((low != 0 || high != 0) && card.stats < MaxStats) card.stat[card.stats++] = {kind, low, max(low, high)};
        };
        const auto fixed = [&](StatKind kind, int value) { add(kind, float(value), float(value)); };
        const auto range = [&](StatKind kind, int low, int high) { add(kind, float(low), float(high)); };
        fixed(ReqLevel, item.iLevel);
        fixed(ReqStrength, item.iStrength);
        fixed(ReqSpirit, item.iSpirit);
        fixed(ReqTalent, item.iTalent);
        fixed(ReqAgility, item.iAgility);
        fixed(ReqHealth, item.iHealth);
        range(DamageLow, d.AttackPower1Min, d.AttackPower1Max);
        range(DamageHigh, d.AttackPower2Min, d.AttackPower2Max);
        fixed(AttackSpeed, item.iAttackSpeed);
        fixed(AttackRange, item.iAttackRange);
        fixed(Critical, item.iCritical);
        range(AttackRating, d.AttackRatingMin, d.AttackRatingMax);
        range(Defense, d.DefenseMin, d.DefenseMax);
        add(Absorb, d.AbsorbMin, d.AbsorbMax);
        add(Block, d.BlockRatingMin, d.BlockRatingMax);
        add(MoveSpeed, d.RunSpeedMin, d.RunSpeedMax);
        range(Integrity, d.IntegrityMin, d.IntegrityMax);
        range(Organic, d.OrganicMin, d.OrganicMax);
        range(Fire, d.FireMin, d.FireMax);
        range(Frost, d.FrostMin, d.FrostMax);
        range(Lightning, d.LightningMin, d.LightningMax);
        range(Poison, d.PoisonMin, d.PoisonMax);
        range(AddHP, d.AddHPMin, d.AddHPMax);
        range(AddMP, d.AddMPMin, d.AddMPMax);
        range(AddSTM, d.AddSTMMin, d.AddSTMMax);
        add(RegenHP, d.HPRegenMin, d.HPRegenMax);
        add(RegenMP, d.MPRegenMin, d.MPRegenMax);
        add(RegenSTM, d.STMRegenMin, d.STMRegenMax);
        range(HealHP, item.sHPRecovery.sMin, item.sHPRecovery.sMax);
        range(HealMP, item.sMPRecovery.sMin, item.sMPRecovery.sMax);
        range(HealSTM, item.sSPRecovery.sMin, item.sSPRecovery.sMax);
        fixed(Potions, item.iPotionStorage);
        fixed(Weight, item.iWeight);
        fixed(Price, item.iSalePrice);
        // Class flags are not single bits, so classes travel by their number.
        card.primary = ClassFlagToCharacterClass(EClassFlag(item.eSpecialization));
        for (int i = 0; i < d.JobBitCodeRandomCount && i < _countof(d.JobBitCodeRandom); ++i)
            card.classes |= 1 << ClassFlagToCharacterClass(EClassFlag(d.JobBitCodeRandom[i]));
        const auto found = catalog.sources.find(request.id);
        SendRows(user, request, found == catalog.sources.end() ? std::vector<Source>() : found->second, reply);
    }
}

void Handle(User* user, const Request& request)
{
    auto& record = Get(user);
    if (TICKCOUNT - record.second >= 1000) { record.second = TICKCOUNT; record.requests = 0; }
    if (++record.requests > 60) return;
    Build();
    Reply reply;
    switch (request.action)
    {
        case Progress:
        {
            std::vector<Found> rows;
            for (const auto& entry : record.found) rows.push_back({entry.first.first, entry.first.second, entry.second});
            return SendRows(user, request, rows, reply);
        }
        case Links: return SendRows(user, request, catalog.links, reply);
        case Npcs: return SendRows(user, request, catalog.npcs, reply);
        case Monsters: return SendRows(user, request, catalog.monsters, reply);
        case Items: return SendRows(user, request, catalog.items, reply);
        case MonsterInfo:
            if (catalog.names.count(request.id)) SendMonster(user, request);
            return;
        case ItemInfo: return SendItem(user, request);
    }
}

void Tick()
{
    for (UINT i = 0; i < USERSERVER->uUsersInGame; ++i)
    {
        User* user = USERSERVER->pcaUserInGame[i];
        if (!user || !user->IsValidAndInGame() || user->iCharacterID <= 0) continue;
        if (!built) Build();
        auto& record = Get(user);
        // A character passes through its saved place while it loads, so wait for a second look.
        const int map = user->GetMapID();
        const auto& place = user->pcUserData->sPosition;
        const bool arrived = map == record.map && (place.iX || place.iZ);
        record.map = map;
        if (arrived)
        {
            const auto listed = catalog.maps.find(map);
            if (listed != catalog.maps.end()) Discover(user, MapKind, map, listed->second);
        }
        if (!record.pending.empty() && TICKCOUNT - record.saved >= 30 * 1000) Flush(record);
    }
}

// The rules that quests use for a shared kill: the party near the killer, and for
// a boss also everyone who fought it, each with their own party.
void Killed(User* killer, UnitData* unit)
{
    // Summoned pets and crystal monsters have an owner.
    if (!built || !killer || !unit || !unit->pcMap || !unit->pcMap->pcBaseMap || unit->pcOwner) return;
    const int id = unit->sCharacterData.iUniqueMonsterID;
    const auto listed = catalog.names.find(id);
    if (listed == catalog.names.end()) return;
    const int map = unit->pcMap->pcBaseMap->iMapID;
    std::set<User*> credited;
    const auto ready = [](User* user)
    {
        return user && user->pcUserData && user->pcUserData->pcSocketData && user->IsValidAndInGame() && user->iCharacterID > 0;
    };
    const auto distance = [](const Point3D& a, const Point3D& b)
    {
        const int x = (a.iX - b.iX) >> 8, z = (a.iZ - b.iZ) >> 8;
        return x * x + z * z;
    };
    const auto credit = [&](User* fighter)
    {
        if (!ready(fighter)) return;
        credited.insert(fighter);
        const auto party = [&](PartyInfo* info)
        {
            if (!info) return;
            for (int i = 0; i < MAX_PARTY_MEMBERS; ++i)
            {
                User* member = i == 0 ? info->pcLeader : info->pcaMembers[i - 1];
                if (ready(member) && member->GetMapID() == fighter->GetMapID() &&
                    distance(member->pcUserData->sPosition, fighter->pcUserData->sPosition) < DISTANCE_MAX_PARTY)
                    credited.insert(member);
            }
        };
        auto* own = fighter->bParty ? fighter->psParty : nullptr;
        if (!own || !own->pcLeader || own->iMembersCount < 2) return;
        if (own->iRaidCount > 0)
            for (int i = 0; i < MAX_RAID; ++i) party(i == 0 ? own->pcRaidLeader : own->pcaRaid[i - 1]);
        else party(own);
    };
    credit(killer);
    Unit* fought = unit->sCharacterData.sMonsterClass == EMonsterClass::Boss ? UNITDATATOUNIT(unit) : nullptr;
    if (fought)
        for (const auto& hit : fought->mapLastDamageReceived)
        {
            auto* data = USERDATABYID(hit.first);
            User* user = data ? USERDATATOUSER(data) : nullptr;
            if (hit.second && TICKCOUNT - hit.second <= 12 * 1000 && ready(user) && user->GetMapID() == map &&
                distance(user->pcUserData->sPosition, unit->sPosition) <= DISTANCE_MAX_BOSS)
                credit(user);
        }
    for (User* user : credited) Discover(user, MonsterKind, id, listed->second);
}

void Disconnect(User* user)
{
    const auto record = records.find(user);
    if (record == records.end()) return;
    if (record->second.character) Flush(record->second);
    records.erase(record);
}
}
