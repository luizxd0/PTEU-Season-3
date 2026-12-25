#pragma once

// The Dex: every map, monster and item, and what a character has found of them.
// The game server owns the data. The client asks page by page and keeps the lists
// that do not change, so only the progress is read again.
namespace Dex
{
    enum { Opcode = 0x6FFF003E, BodySize = 7800, MaxStats = 32 };

    enum Action : short { Progress, Links, Npcs, Monsters, Items, MonsterInfo, ItemInfo, ActionCount };
    enum Kind : short { MapKind = 1, MonsterKind = 2 };
    enum LinkFlag : short { Boss = 1, Minion = 2 };

    // Low and high are the range an item can roll. Equal values are fixed.
    enum StatKind : int
    {
        ReqLevel, ReqStrength, ReqSpirit, ReqTalent, ReqAgility, ReqHealth,
        DamageLow, DamageHigh,      // the weakest and the best roll, each from minimum to maximum
        AttackSpeed, AttackRange, Critical, AttackRating,
        Defense, Absorb, Block, MoveSpeed, Integrity,
        Organic, Fire, Frost, Lightning, Poison,
        AddHP, AddMP, AddSTM, RegenHP, RegenMP, RegenSTM,
        HealHP, HealMP, HealSTM, Potions, Weight, Price, StatKinds
    };

    struct Request
    {
        unsigned short length = sizeof(Request), flags = 0;
        unsigned header = Opcode;
        short action = 0, page = 0;
        int id = 0;
    };

    struct Found { short kind, id; int amount; };           // amount: kills, or 1 for a map
    struct Link { short map, monster, flags; };
    struct Npc { short map, unused; int id; char name[40], model[52]; };
    struct Monster { short id, level; int boss; char name[32], model[64]; };
    struct Item { unsigned code; short level, sources; char name[32]; };
    struct Drop { unsigned code; float chance; };           // percent per kill, or -1 while its quest is active
    struct Source { short monster, unused; float chance; };
    struct Stat { int kind; float low, high; };

    struct MonsterCard
    {
        int hp, exp, damageMin, damageMax, attackRating, defense, absorb, block;
        int type, nature, rolls, goldMin, goldMax;
        float goldChance;
        short element[8];
    };

    struct ItemCard
    {
        int primary, classes, stats;   // a class number, and one bit for each class number
        Stat stat[MaxStats];
    };

    struct Reply
    {
        unsigned short length = 0, flags = 0;
        unsigned header = Opcode;
        short action = 0, page = 0, pages = 0, count = 0;
        int id = 0;
        char body[BodySize] = {};

        enum { HeadSize = 20 };

        static int RowSize(int action)
        {
            static const int sizes[] = { sizeof(Found), sizeof(Link), sizeof(Npc), sizeof(Monster), sizeof(Item),
                sizeof(Drop), sizeof(Source) };
            return action >= 0 && action < ActionCount ? sizes[action] : 0;
        }

        // The details carry one card before their rows.
        static int CardSize(int action)
        {
            return action == MonsterInfo ? int(sizeof(MonsterCard)) : action == ItemInfo ? int(sizeof(ItemCard)) : 0;
        }

        static int Capacity(int action) { return (BodySize - CardSize(action)) / RowSize(action); }

        int Size() const { return HeadSize + CardSize(action) + count * RowSize(action); }

        bool Valid(int received) const
        {
            if (received < HeadSize || action < 0 || action >= ActionCount || count < 0 || count > Capacity(action) ||
                page < 0 || pages < 1 || page >= pages || received != Size()) return false;
            return action != ItemInfo || (Card<ItemCard>().stats >= 0 && Card<ItemCard>().stats <= MaxStats);
        }

        template <class T> T& Card() { return *reinterpret_cast<T*>(body); }
        template <class T> const T& Card() const { return *reinterpret_cast<const T*>(body); }
        template <class T> T* Rows() { return reinterpret_cast<T*>(body + CardSize(action)); }
        template <class T> const T* Rows() const { return reinterpret_cast<const T*>(body + CardSize(action)); }
    };

    static_assert(sizeof(Request) == 16 && sizeof(Found) == 8 && sizeof(Link) == 6 && sizeof(Npc) == 100 &&
        sizeof(Monster) == 104 && sizeof(Item) == 40 && sizeof(Drop) == 8 && sizeof(Source) == 8 && sizeof(Stat) == 12 &&
        sizeof(MonsterCard) == 72 && sizeof(ItemCard) == 396 && sizeof(Reply) == Reply::HeadSize + BodySize &&
        StatKinds <= 34, "Dex packet layout");
}
