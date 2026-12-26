#pragma once
#include <cctype>
#include <climits>
#include <cstring>

// The Market and the personal shops. A shop belongs to a character. Its items are kept by the login server,
// so it stays open while its owner is away. The client asks the game server, which knows where the character
// is and passes the request on. The login server owns bags, gold and credits, and answers the client itself.
namespace Market
{
    enum { Opcode = 0x6FFF0040, BodySize = 7800 };
    enum { Slots = 30, OpenHours = 24, FeePercent = 5, MinCredits = 10, MaxCredits = 1000000, Reach = 400, TitleSize = 40, MaxStack = 30000 };

    enum Action : short
    {
        Browse, Shops, Signs,       // rows of the Market, of its Players tab and of the shops in this town
        Mine, Visit, Sales,         // the own shop, another shop and what was sold
        Details,                    // the complete item of one listing
        Add, Remove, Price, Settings, Open, Close, Buy,
        Notice, Take, Give,         // only answers: a message, an item that left the bag, an item for the bag
        ClearSales,                 // empties the history. Gold that still waits for the seller stays in it
        ActionCount
    };
    enum Currency : char { Gold, Credits, AnyCurrency };
    enum Category : char { AllItems, Weapons, Armor, Accessories, Materials, Potions, Premiums, Cosmetics, Others, Categories };
    enum Sort : char { Newest, ByName, ByLevel, ByPrice };

    struct Request
    {
        unsigned short length = sizeof(Request), flags = 0;
        unsigned header = Opcode;
        short action = 0, first = 0;            // first row wanted
        int id = 0;                             // a listing, or the character that owns a shop
        int price = 0;                          // the price to set, or the price the buyer agreed to
        char currency = Gold, slot = -1, category = AllItems, sort = Newest;
        char display = 0, market = 1, rarity = 0, reversed = 0;
        int spec = -1;                          // -1 for all, 0 for none, or a class flag
        short minLevel = 0, maxLevel = 0;       // 0 for no limit
        int minPrice = 0, maxPrice = 0, map = 0;
        char text[TitleSize] = {};              // search words, or the name of the shop
    };

    // An item goes along only when it is put in the shop.
    struct AddRequest
    {
        Request request;
        ::Item item;
    };

    // How the owner looked when the shop opened. A figure with this look stands at the shop until it closes,
    // also while the owner plays on or is offline. The models are files in char\tmABCD.
    struct Look
    {
        char body[24], head[24];
        unsigned left, right;                   // item codes, or 0
        short angle;
        char job, unused;

        static bool Model(const char (&name)[24], const char* type)
        {
            const size_t size = strnlen(name, sizeof(name));
            if (size < 5 || size >= sizeof(name) || _stricmp(name + size - 4, type)) return false;
            for (size_t i = 0; i < size - 4; ++i)
                if (!isalnum((unsigned char)name[i]) && name[i] != '_' && name[i] != '-') return false;
            return true;
        }
        static bool Hand(unsigned code) { return !code || code >> 24 == 0x01 || code >> 16 == 0x0204 || code >> 16 == 0x0303; }
        // It comes from a client and is drawn by all others.
        bool Valid() const
        {
            return Model(body, ".ini") && (!head[0] || Model(head, ".inf")) && Hand(left) && Hand(right) &&
                angle >= 0 && angle < 4096 && job > 0 && job <= 10;
        }
    };

    struct OpenRequest
    {
        Request request;
        Look look;
    };

    inline int RequestSize(int action)
    {
        return action == Add ? sizeof(AddRequest) : action == Open ? sizeof(OpenRequest) : sizeof(Request);
    }

    struct NetRequest : Packet
    {
        int object, character, map, x, y, z;
        Request request;
        ::Item item;
        Look look;
    };

    struct Row
    {
        int id, shop, x, z, price, spec, minutes;
        unsigned code;
        short level, map;
        char currency, rarity, online, unused;
        short count, unused2;                   // potions in the stack, 1 for other items
        char name[32], seller[24];
    };
    struct ShopRow
    {
        int shop, x, y, z, minutes;             // minutes since it opened
        short items, map;
        char online, unused[3];
        char title[TitleSize], seller[24];
        Look look;                              // only in the shops of this town
    };
    struct SlotRow
    {
        int id, price, spec;
        unsigned code;
        short level;
        char slot, currency, rarity, display;
        short count;
        char name[32];
    };
    struct SaleRow
    {
        int price, fee, minutes;
        unsigned code;
        char currency, rarity, paid, unused;
        char name[32], buyer[24];
    };
    struct ShopCard
    {
        int shop, map, x, z, secondsLeft;       // 0 seconds for a closed shop
        char market, online, unused[2];
        char title[TitleSize], seller[24];
    };
    struct NoticeCard { int bad; char text[160]; };

    struct Reply
    {
        unsigned short length = 0, flags = 0;
        unsigned header = Opcode;
        short action = 0, first = 0, count = 0, total = 0;
        int id = 0;
        char body[BodySize] = {};

        enum { HeadSize = 20 };

        static int RowSize(int action)
        {
            switch (action)
            {
                case Browse: return sizeof(Row);
                case Shops: case Signs: return sizeof(ShopRow);
                case Mine: case Visit: return sizeof(SlotRow);
                case Sales: return sizeof(SaleRow);
                case Details: case Take: case Give: return sizeof(::Item);
                case Notice: return sizeof(NoticeCard);
            }
            return 0;
        }
        static int CardSize(int action) { return action == Mine || action == Visit ? int(sizeof(ShopCard)) : 0; }
        static int Capacity(int action) { return RowSize(action) ? (BodySize - CardSize(action)) / RowSize(action) : 0; }
        int Size() const { return HeadSize + CardSize(action) + count * RowSize(action); }

        bool Valid(int received) const
        {
            return received >= HeadSize && action >= 0 && action < ActionCount && count >= 0 &&
                count <= Capacity(action) && first >= 0 && total >= 0 && received == Size();
        }

        ShopCard& Card() { return *reinterpret_cast<ShopCard*>(body); }
        const ShopCard& Card() const { return *reinterpret_cast<const ShopCard*>(body); }
        template <class T> T* Rows() { return reinterpret_cast<T*>(body + CardSize(action)); }
        template <class T> const T* Rows() const { return reinterpret_cast<const T*>(body + CardSize(action)); }
    };

    static_assert(sizeof(Request) == 88 && sizeof(Row) == 100 && sizeof(Look) == 60 && sizeof(ShopRow) == 152 && sizeof(SlotRow) == 56 &&
        sizeof(SaleRow) == 76 && sizeof(ShopCard) == 88 && sizeof(Reply) == Reply::HeadSize + BodySize &&
        sizeof(ShopCard) + Slots * sizeof(SlotRow) <= BodySize, "Market packet layout");

    inline bool Town(int map) { return map == MAPID_RicartenTown || map == MAPID_PillaiTown; }

    // Taken from the price of a sale. Credits round up, so a sale never costs less than one of them.
    inline int Fee(int price, int currency)
    {
        if (price <= 0) return 0;
        return int((__int64(price) * FeePercent + (currency == Credits ? 99 : 0)) / 100);
    }

    // What a character may carry. The same limits as for the old personal shop, without the Gold Bag.
    inline int GoldLimit(int level, int rank)
    {
        if (level <= 10) return 200000;
        switch (rank)
        {
            case 0: return level * 200000 - 1800000;
            case 1: return 10000000;
            case 2: return 50000000;
            case 3: return 500000000;
        }
        return 750000000;
    }

    // Mana, life and stamina. A stack is one item of a shop and has one price.
    inline bool IsPotion(unsigned code) { return code >> 16 >= 0x0401 && code >> 16 <= 0x0403; }
    inline int CountOf(unsigned code, const ::Item& item) { return IsPotion(code) ? item.iPotionCount : 1; }

    inline Category CategoryOf(unsigned code)
    {
        const unsigned kind = code >> 16;
        if (IsPotion(code)) return Potions;
        if (kind >> 8 == 0x01) return Weapons;
        switch (kind)
        {
            case 0x0201: case 0x0202: case 0x0203: case 0x0204: case 0x0205: case 0x0302: case 0x0303: return Armor;
            case 0x0235: case 0x0301: case 0x0304: case 0x0305: case 0x0306: return Accessories;
            case 0x0307: case 0x0309: case 0x0310: case 0x0313: case 0x0601: case 0x0A02: return Materials;
            case 0x080B: case 0x080C: case 0x080F: case 0x0811: return Premiums;
            case 0x0206: case 0x0207: case 0x0210: case 0x0211: return Cosmetics;
        }
        return Others;
    }

    // Why an item cannot go to a shop, or null. The rules of the old personal shop and of trading.
    inline const char* Refusal(const ::Item& source)
    {
        ::Item item;
        memcpy(&item, &source, sizeof(item));   // ItemID has no const access
        const unsigned code = item.sItemID.ToInt(), kind = code >> 16;
        if (IsPotion(code)) return nullptr;
        if (kind >> 8 == 0x04 || kind >> 8 == 0x05 || !code) return "This cannot go to the shop.";
        if (kind == 0x0701 || kind == 0x0902 || item.eCraftType == ITEMCRAFTTYPE_QuestWeapon)
            return "Quest items cannot go to the shop.";
        if ((item.eItemFlags & EItemFlag::ForceAllowDrop) == EItemFlag::ForceAllowDrop) return "Event items cannot go to the shop.";
        switch (item.sItemID.ToItemID())
        {
            case ITEMID_BeginnerAxe: case ITEMID_BeginnerClaw: case ITEMID_BeginnerHammer: case ITEMID_BeginnerJavelin:
            case ITEMID_BeginnerScythe: case ITEMID_BeginnerBoots: case ITEMID_BeginnerGauntlet: case ITEMID_BeginnerBracelet:
            case ITEMID_BeginnerBow: case ITEMID_BeginnerDagger: case ITEMID_BeginnerPhantom: case ITEMID_BeginnerStaff:
            case ITEMID_BeginnerSword: case ITEMID_GrumpyArmor: case ITEMID_GrumpyRobe:
            case ITEMID_Season1CostumeArmor: case ITEMID_Season2CostumeArmor: case ITEMID_Season3CostumeArmor:
            case ITEMID_Season4CostumeArmor: case ITEMID_Season1CostumeRobe: case ITEMID_GoldVaultChest:
                return "This item belongs to your character.";
            default: break;
        }
        const Category category = CategoryOf(code);
        if (item.bDisallowDrop && category != Premiums && category != Cosmetics && kind != 0x0307)
            return "This item belongs to your character.";
        return nullptr;
    }
}
