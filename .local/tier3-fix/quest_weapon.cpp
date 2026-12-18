// Compatibility with quest weapons created by the bundled native quest system.
#include <stddef.h>

struct QuestItem {
    char beforeId[0x18];
    unsigned id;
    char beforeUnique[0xE0 - 0x1C];
    int unique;
    char beforeCraft[0x1D4 - 0xE4];
    int craft;
    int effect;
    unsigned short age;
    unsigned short monster;
    unsigned short remaining;
    unsigned short required;
    unsigned short agingChecksum;
    char remainder[0x214 - 0x1E6];
};
static_assert(sizeof(QuestItem) == 0x214);
static_assert(offsetof(QuestItem, monster) == 0x1DE);

extern "C" int __cdecl NativeSave(QuestItem* item);

extern "C" int __cdecl SaveWithQuestTarget(QuestItem* item) {
    if (item && item->craft == 7 && item->unique == 2 && item->monster == 0 &&
        item->required > 0 && item->age <= 3) {
        const unsigned weaponType = (item->id >> 16) & 0xFF;
        unsigned short stage = item->age ? item->age : 1;
        unsigned short target = 0;
        if (weaponType == 4 || weaponType == 9) {
            target = 9999;
        } else if (weaponType == 6 || weaponType == 8) {
            target = stage + 3;
        } else if (weaponType == 1 || weaponType == 2 || weaponType == 5 || weaponType == 7 || weaponType == 10) {
            target = stage;
        }
        if (target) {
            item->monster = target;
            // Match the native ReformMixItem checksum without changing item identity.
            const unsigned checksum = *reinterpret_cast<unsigned*>(reinterpret_cast<char*>(item) + 0x10);
            const unsigned mix = ((item->required + 1) * 17 + target * 7 + item->age * 3) * item->craft;
            const unsigned value = mix ^ checksum;
            item->agingChecksum = static_cast<unsigned short>(value ^ (value >> 16));
        }
    }
    return NativeSave(item);
}
