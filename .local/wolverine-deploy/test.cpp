#define WOLVERINE_TEST
#include "wolverine.cpp"
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <windows.h>

volatile unsigned gameHour;
static Map mapData{};
static MapServer server{};
static Unit wild[3]{};
static Unit pet{};
static Unit npc{};
static Unit other{};
static Character ordinary[2]{};
static Animation dead{dieAnimation};
static unsigned expectedCount;
static int expectedWeight;
static int updated;
static int healthChanges;
static int animationStarts;

extern "C" void __fastcall NativeUpdate(MapServer*, void*, Map* map) {
    assert(map->spawnCount == expectedCount && map->totalWeight == expectedWeight);
    int weight = 0;
    for (unsigned index = 0; index < map->spawnCount; ++index) {
        const Spawn& entry = map->entries[index];
        assert(entry.cumulativeWeight == weight);
        weight += entry.weight;
    }
    assert(weight == map->totalWeight);
    map->wasNight = gameHour < 4 || gameHour >= 23;
    ++updated;
}

extern "C" void __fastcall NativeSetHealth(Unit* unit, void*, int health) {
    assert(unit == wild || unit == wild + 1);
    assert(unit->active && !unit->killer && !unit->animation && health == 0);
    ++healthChanges;
}

extern "C" int __fastcall NativeAnimate(Unit* unit, void*, int animation) {
    assert(unit == wild || unit == wild + 1);
    assert(animation == dieAnimation && healthChanges == animationStarts + 1);
    unit->animation = &dead;
    ++animationStarts;
    return 1;
}

static void CheckTick(unsigned hour, unsigned count, int weight) {
    gameHour = hour;
    expectedCount = count;
    expectedWeight = weight;
    UpdateMapWithWolverines(&server, nullptr, &mapData);
}

int wmain(int argc, wchar_t** argv) {
    assert(argc == 2);
    HMODULE dll = LoadLibraryExW(argv[1], nullptr, DONT_RESOLVE_DLL_REFERENCES);
    if (!dll) {
        printf("DLL mapping failed with Win32 error %lu\n", GetLastError());
        return 1;
    }
    assert(GetProcAddress(dll, "WinMain"));
    assert(FreeLibrary(dll));

    mapData.stage = &mapData;
    for (int index = 0; index < 3; ++index) {
        wild[index].character.type = monsterType;
        wild[index].character.monsterId = 1191 + index;
        wild[index].killer = &server;
        mapData.units[index] = wild + index;
    }
    wild[2].animation = &dead;
    pet.active = 1;
    pet.owner = &pet;
    pet.character.type = monsterType;
    pet.character.monsterId = 1191;
    npc.active = 1;
    npc.character.monsterId = 1192;
    npc.character.type = 2;
    other.active = 1;
    other.character.monsterId = 1194;
    other.character.type = monsterType;
    mapData.units[3] = &pet;
    mapData.units[4] = &npc;
    mapData.units[5] = &other;
    mapData.aliveUnits = 6;
    mapData.unitSlotsUsed = 6;

    mapData.entries[0] = {"First mob", 4, ordinary, 0};
    mapData.entries[1] = {"Bronze Wolverine", 1, &wild[0].character, 4};
    mapData.entries[2] = {"Silver Wolverine", 2, &wild[1].character, 5};
    mapData.entries[3] = {"Second mob", 7, ordinary + 1, 7};
    mapData.entries[4] = {"Golden Wolverine", 3, &wild[2].character, 14};
    mapData.spawnCount = 5;
    mapData.totalWeight = 17;
    Spawn original[maxSpawnEntries];
    CopySpawns(original, mapData.entries, mapData.spawnCount);

    CheckTick(17, 2, 11);
    assert(!animationStarts);
    for (Unit& unit : wild)
        unit.active = 1;
    CheckTick(18, 5, 17);
    assert(!animationStarts);
    CheckTick(22, 5, 17);
    CheckTick(23, 5, 17);
    CheckTick(0, 5, 17);
    CheckTick(3, 5, 17);
    assert(!animationStarts);

    CheckTick(4, 2, 11);
    assert(animationStarts == 2 && healthChanges == 2);
    assert(wild[0].animation == &dead && wild[1].animation == &dead);
    assert(wild[2].animation == &dead && wild[2].killer == &server);
    assert(!pet.animation && !npc.animation && !other.animation);
    assert(mapData.aliveUnits == 6 && wild[0].active && wild[1].active);
    assert(mapData.spawnCount == 5 && mapData.totalWeight == 17);
    assert(!memcmp(original, mapData.entries, 5 * sizeof(Spawn)));

    CheckTick(4, 2, 11);
    CheckTick(5, 2, 11);
    assert(animationStarts == 2 && healthChanges == 2);

    server.forceDay = 1;
    CheckTick(19, 2, 11);
    server.forceDay = 0;
    server.forceNight = 1;
    CheckTick(16, 5, 17);
    server.forceNight = 0;

    mapData.entries[0] = {"Bronze Wolverine", 5, &wild[0].character, 0};
    mapData.spawnCount = 1;
    mapData.totalWeight = 5;
    CheckTick(10, 0, 0);
    assert(updated == 12 && mapData.spawnCount == 1 && mapData.totalWeight == 5);

    printf("DLL mapping, 18:00 spawn window, 04:00 death animations, and protected units passed.\n");
}
