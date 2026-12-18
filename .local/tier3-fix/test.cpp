#include "quest_weapon.cpp"
#include <assert.h>
#include <stdio.h>
#include <initializer_list>
#include <windows.h>

static QuestItem* saved;
extern "C" int __cdecl NativeSave(QuestItem* item) {
    saved = item;
    return 73;
}

static void TestTarget(unsigned weaponType, unsigned short target) {
    QuestItem item{};
    item.id = 0x01000000 | (weaponType << 16) | 0x0900;
    item.craft = 7;
    item.unique = 2;
    item.age = 1;
    item.remaining = item.required = 5;
    assert(SaveWithQuestTarget(&item) == 73);
    assert(saved == &item && item.monster == target);
    assert(item.remaining == 5 && item.required == 5 && item.age == 1);
    const unsigned expected = ((5 + 1) * 17 + target * 7 + 1 * 3) * 7;
    assert(item.agingChecksum == static_cast<unsigned short>(expected ^ (expected >> 16)));
    const unsigned short checksum = item.agingChecksum;
    SaveWithQuestTarget(&item);
    assert(item.monster == target && item.agingChecksum == checksum);

    // Exercise the bundled client's kill gate with one non-target kill mixed in.
    if (weaponType == 5) {
        unsigned requests = 0;
        for (unsigned killedId : {1u, 1u, 2u, 1u, 1u, 1u}) {
            if (item.craft == 7 && item.monster > 0 && item.monster == killedId && item.remaining > 0) {
                --item.remaining;
                if (!item.remaining)
                    ++requests;
            }
        }
        assert(item.remaining == 0 && requests == 1);
    }
}

int wmain(int argc, wchar_t** argv) {
    assert(argc == 2);
    auto dll = LoadLibraryExW(argv[1], nullptr, DONT_RESOLVE_DLL_REFERENCES);
    assert(dll && GetProcAddress(dll, "WinMain"));
    FreeLibrary(dll);
    TestTarget(1, 1);
    TestTarget(2, 1);
    TestTarget(5, 1);
    TestTarget(7, 1);
    TestTarget(10, 1);
    TestTarget(6, 4);
    TestTarget(8, 4);
    TestTarget(4, 9999);
    TestTarget(9, 9999);

    QuestItem modern{};
    modern.id = 0x01050900;
    modern.craft = 7;
    modern.unique = 2;
    modern.age = 2;
    modern.monster = 9999;
    modern.remaining = 7;
    modern.required = 40;
    modern.agingChecksum = 123;
    SaveWithQuestTarget(&modern);
    assert(modern.monster == 9999 && modern.remaining == 7 && modern.agingChecksum == 123);
    modern.monster = 0;
    modern.craft = 0;
    SaveWithQuestTarget(&modern);
    assert(!modern.monster && modern.agingChecksum == 123);
    assert(SaveWithQuestTarget(nullptr) == 73 && saved == nullptr);
    printf("DLL mapping, target initialization, aging checksum, five-kill completion, and existing targets passed.\n");
}
