// Map update for the bundled 2022 Win32 game server. The offsets come from its matching PDB.
#include <stddef.h>
#include <intrin.h>

namespace {
constexpr unsigned maxSpawnEntries = 50;
constexpr int maxActiveUnits = 1024;
constexpr int monsterType = 1;
constexpr int dieAnimation = 0x120;

struct Character {
    char beforeType[0xA8];
    int type;
    char beforeMonsterId[0x150 - 0xAC];
    int monsterId;
};

struct Spawn {
    char name[32];
    int weight;
    Character* character;
    int cumulativeWeight;
};

struct Animation {
    int type;
};

struct Unit {
    char beforeActive[0x148];
    int active;
    char beforeCharacter[0x388C - 0x14C];
    Character character;
    char beforeAnimation[0x46D0 - 0x388C - sizeof(Character)];
    Animation* animation;
    char beforeOwner[0x46E4 - 0x46D4];
    void* owner;
    char beforeKiller[0x47B4 - 0x46E8];
    void* killer;
};

struct Map {
    char beforeStage[4];
    void* stage;
    char beforeSpawns[0x9C880 - 8];
    Spawn entries[maxSpawnEntries];
    int totalWeight;
    unsigned spawnCount;
    char beforeNight[0x9D444 - 0x9D120];
    int wasNight;
    Unit* units[maxActiveUnits];
    int aliveUnits;
    int unitSlotsUsed;
};

struct MapServer {
    char beforeForceNight[0x9C];
    int forceNight;
    int forceDay;
};

static_assert(sizeof(void*) == 4);
static_assert(sizeof(Spawn) == 0x2C);
static_assert(offsetof(Unit, character) + offsetof(Character, monsterId) == 0x39DC);
static_assert(offsetof(Unit, character) + offsetof(Character, type) == 0x3934);
static_assert(offsetof(Unit, animation) == 0x46D0);
static_assert(offsetof(Unit, owner) == 0x46E4);
static_assert(offsetof(Unit, killer) == 0x47B4);
static_assert(offsetof(Map, entries) == 0x9C880);
static_assert(offsetof(Map, totalWeight) == 0x9D118);
static_assert(offsetof(Map, wasNight) == 0x9D444);
static_assert(offsetof(Map, units) == 0x9D448);
static_assert(offsetof(Map, unitSlotsUsed) == 0x9E44C);

inline bool IsWolverine(const Character& character) {
    return character.monsterId >= 1191 && character.monsterId <= 1193;
}

inline void CopySpawns(Spawn* destination, const Spawn* source, unsigned count) {
    __movsd(reinterpret_cast<unsigned long*>(destination),
            reinterpret_cast<const unsigned long*>(source),
            count * (sizeof(Spawn) / sizeof(unsigned long)));
}
}

extern "C" void __fastcall NativeUpdate(MapServer* mapServer, void*, Map* map);
extern "C" void __fastcall NativeSetHealth(Unit* unit, void*, int health);
extern "C" int __fastcall NativeAnimate(Unit* unit, void*, int animation);

#ifdef WOLVERINE_TEST
extern volatile unsigned gameHour;
#else
#define gameHour (*reinterpret_cast<volatile const unsigned*>(0x07AAC88C))
#endif

static void StartWolverineDeaths(Map& map) {
    for (int slot = 0; slot < map.unitSlotsUsed && slot < maxActiveUnits; ++slot) {
        Unit* unit = map.units[slot];
        if (!unit || !unit->active || unit->owner || unit->character.type != monsterType ||
            !IsWolverine(unit->character) || (unit->animation && unit->animation->type == dieAnimation))
            continue;

        unit->killer = nullptr;
        NativeSetHealth(unit, nullptr, 0);
        NativeAnimate(unit, nullptr, dieAnimation);
    }
}

extern "C" void __fastcall UpdateMapWithWolverines(MapServer* mapServer, void*, Map* map) {
    const unsigned hour = gameHour;
    const bool wolverineNight = mapServer->forceNight || (!mapServer->forceDay && (hour >= 18 || hour < 4));
    if (!map->stage || wolverineNight) {
        NativeUpdate(mapServer, nullptr, map);
        return;
    }

    const unsigned originalCount = map->spawnCount;
    unsigned first = 0;
    if (originalCount <= maxSpawnEntries) {
        while (first < originalCount) {
            const Character* character = map->entries[first].character;
            if (character && IsWolverine(*character))
                break;
            ++first;
        }
    } else {
        first = originalCount;
    }

    if (map->wasNight || first < originalCount)
        StartWolverineDeaths(*map);

    if (first == originalCount) {
        NativeUpdate(mapServer, nullptr, map);
        return;
    }

    Spawn originalEntries[maxSpawnEntries];
    CopySpawns(originalEntries, map->entries, originalCount);
    const int originalWeight = map->totalWeight;

    unsigned next = first;
    int weight = originalEntries[first].cumulativeWeight;
    for (unsigned index = first + 1; index < originalCount; ++index) {
        const Spawn& entry = originalEntries[index];
        if (entry.character && IsWolverine(*entry.character))
            continue;

        CopySpawns(map->entries + next, &entry, 1);
        map->entries[next].cumulativeWeight = weight;
        weight += entry.weight;
        ++next;
    }
    map->spawnCount = next;
    map->totalWeight = weight;
    NativeUpdate(mapServer, nullptr, map);
    CopySpawns(map->entries, originalEntries, originalCount);
    map->spawnCount = originalCount;
    map->totalWeight = originalWeight;
}
