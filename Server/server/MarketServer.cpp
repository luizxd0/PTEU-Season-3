#include "stdafx.h"
#include "MarketServer.h"
#include <algorithm>
#include <ctime>
#include <map>
#include <unordered_map>
#include <unordered_set>

namespace Market
{
namespace
{
    enum State { InShop, Sold, TakenBack, SoldAndCleared };

    struct Goods
    {
        int id = 0, character = 0, slot = 0, price = 0, currency = Gold, display = 0;
        time_t listed = 0;
        ::Item item{};
        std::string words;      // name in lower case, for the search

        unsigned Code() const { return *reinterpret_cast<const unsigned*>(&item.sItemID); }
        int Rarity() const { return max(1, int(item.eRarity)); }
        int Count() const { return CountOf(Code(), item); }
        bool ForSale() const { return price > 0 && !display; }
    };

    struct Shop
    {
        int character = 0;
        std::string account, name, title;
        bool market = true;
        int map = 0, x = 0, y = 0, z = 0;
        time_t opened = 0, closes = 0;
        int goods[Slots] = {};  // listing in each slot, or 0
        Look look{};            // of the figure that stands at the shop

        bool IsOpen(time_t now) const { return closes > now; }
    };

    // Gold that waits for a seller who is not in the game.
    struct Debt { int id, character, gold; std::string item; };

    std::map<int, Goods> goods;             // by listing
    std::map<int, Shop> shops;              // by character
    std::vector<Debt> debts;
    std::unordered_map<int, time_t> arrived; // since when each character is in the game
    bool ready = false;
    time_t tried = 0;

    // The connection is locked while it is open, so nothing here may open it twice.
    class Database
    {
        SQLConnection* db;
        bool open;
    public:
        Database() : db(SQLCONNECTION(DATABASEID_UserDB_PrimaryServer_2)), open(db && db->Open()) {}
        ~Database() { if (open) db->Close(); }
        bool Prepare(const char* query) { return open && db->Prepare(query); }
        void Bind(int at, const int& value) { db->BindParameterInput(at, PARAMTYPE_Integer, const_cast<int*>(&value)); }
        void Bind(int at, const std::string& value) { db->BindParameterInput(at, PARAMTYPE_String, const_cast<char*>(value.c_str())); }
        void Bind(int at, const Look& value) { db->BindParameterInput(at, PARAMTYPE_Binary, const_cast<Look*>(&value), sizeof(value)); }
        void Bind(int at, const ::Item& value) { db->BindParameterInput(at, PARAMTYPE_Binary, const_cast<::Item*>(&value), sizeof(value)); }
        bool Run() { return db->Execute() != FALSE; }
        bool Change() { return db->ExecuteUpdate() != FALSE; }
        bool Next() { return db->Fetch() != FALSE; }
        int Int(int at) { int value = 0; db->GetData(at, PARAMTYPE_Integer, &value); return value; }
        std::string Text(int at) { char value[64] = {}; db->GetData(at, PARAMTYPE_String, value, sizeof(value)); return value; }
        void Read(int at, ::Item& item) { db->GetBinaryData(at, &item, sizeof(item)); }
        void Read(int at, Look& look) { db->GetBinaryData(at, &look, sizeof(look)); }
    };

    std::string Print(const char* format, ...)
    {
        char text[160];
        va_list values;
        va_start(values, format);
        _vsnprintf_s(text, _TRUNCATE, format, values);
        va_end(values);
        return text;
    }

    std::string Lower(std::string text)
    {
        for (char& c : text) c = char(tolower((unsigned char)c));
        return text;
    }

    std::string Money(int amount, int currency)
    {
        std::string text = std::to_string(amount);
        for (int at = int(text.size()) - 3; at > 0; at -= 3) text.insert(at, ",");
        return text + (currency == Credits ? (amount == 1 ? " Credit" : " Credits") : " Gold");
    }

    // The name with the size of a stack.
    std::string NameOf(::Item& item)
    {
        const unsigned code = item.sItemID.ToInt();
        return IsPotion(code) ? Print("%dx %s", CountOf(code, item), item.szItemName) : item.szItemName;
    }

    // Printable text only, without spaces at the ends.
    std::string Clean(const char* text, int size)
    {
        std::string result;
        for (int i = 0; i < size && text[i]; ++i)
            if ((unsigned char)text[i] >= 32 && text[i] != 127) result += text[i];
        while (!result.empty() && result.back() == ' ') result.pop_back();
        result.erase(0, min(result.size(), result.find_first_not_of(' ')));
        return result;
    }

    void Load()
    {
        goods.clear();
        shops.clear();
        debts.clear();
        const time_t now = time(nullptr);
        {
            Database db;
            if (!db.Prepare("SELECT CharacterID,AccountName,CharacterName,Title,CAST(OnMarket AS int),Map,X,Y,Z,"
                "ISNULL(DATEDIFF(SECOND,OpenedAt,GETDATE()),0),"
                "ISNULL(CASE WHEN ClosesAt>GETDATE() THEN DATEDIFF(SECOND,GETDATE(),ClosesAt) END,0),"
                "CAST(ISNULL(DATALENGTH(Look),0) AS int),Look FROM dbo.MarketStall") || !db.Run()) return;
            while (db.Next())
            {
                Shop shop;
                shop.character = db.Int(1);
                shop.account = db.Text(2);
                shop.name = db.Text(3);
                shop.title = db.Text(4);
                shop.market = db.Int(5) != 0;
                shop.map = db.Int(6);
                shop.x = db.Int(7);
                shop.y = db.Int(8);
                shop.z = db.Int(9);
                shop.opened = now - db.Int(10);
                const int left = db.Int(11);
                shop.closes = left > 0 ? now + left : 0;
                if (db.Int(12) == sizeof(Look)) db.Read(13, shop.look);
                if (!shop.look.Valid()) shop.look = Look{};
                shops[shop.character] = shop;
            }
        }
        {
            Database db;
            if (!db.Prepare("SELECT ID,CharacterID,Slot,Price,Currency,DisplayOnly,DATEDIFF(SECOND,ListedAt,GETDATE()),"
                "CAST(DATALENGTH(Item) AS int),Item FROM dbo.MarketItem WHERE State=0") || !db.Run()) return;
            while (db.Next())
            {
                Goods entry;
                entry.id = db.Int(1);
                entry.character = db.Int(2);
                entry.slot = db.Int(3);
                entry.price = db.Int(4);
                entry.currency = db.Int(5);
                entry.display = db.Int(6);
                entry.listed = now - db.Int(7);
                const int size = db.Int(8);
                const auto shop = shops.find(entry.character);
                if (size != sizeof(::Item) || shop == shops.end() || entry.slot < 0 || entry.slot >= Slots ||
                    shop->second.goods[entry.slot])
                {
                    WARN("Market: listing %d cannot be used (size %d, slot %d)", entry.id, size, entry.slot);
                    continue;
                }
                db.Read(9, entry.item);
                entry.item.szItemName[sizeof(entry.item.szItemName) - 1] = 0;
                entry.words = Lower(entry.item.szItemName);
                shop->second.goods[entry.slot] = entry.id;
                goods[entry.id] = entry;
            }
        }
        {
            Database db;
            if (!db.Prepare("SELECT ID,CharacterID,Price-Fee,ItemName FROM dbo.MarketItem WHERE State=1 AND Paid=0 AND Currency=0") || !db.Run()) return;
            while (db.Next())
            {
                Debt debt{db.Int(1), db.Int(2), db.Int(3)};
                debt.item = db.Text(4);
                debts.push_back(debt);
            }
        }
        ready = true;
    }

    // --- Answers --------------------------------------------------------------

    template <class T> void Copy(T& field, const std::string& text) { strncpy_s(field, text.c_str(), _TRUNCATE); }

    void Send(User* user, Reply& reply)
    {
        reply.length = (unsigned short)reply.Size();
        SENDPACKET(user, reinterpret_cast<Packet*>(&reply), TRUE);
    }

    void Tell(User* user, const std::string& text, bool bad = false)
    {
        Reply reply;
        reply.action = Notice;
        reply.count = reply.total = 1;
        auto& card = *reply.Rows<NoticeCard>();
        card.bad = bad;
        Copy(card.text, text);
        Send(user, reply);
    }

    void SendItem(User* user, Action action, int id, const ::Item& item)
    {
        Reply reply;
        reply.action = action;
        reply.id = id;
        reply.count = reply.total = 1;
        CopyMemory(reply.body, &item, sizeof(item));
        Send(user, reply);
    }

    void SendGold(User* user)
    {
        auto data = user->pcUserData;
        data->iSaveGold = data->sCharacterData.iGold = data->GetGold();
        PacketSetCharacterGold balance{};
        balance.iLength = sizeof(balance);
        balance.iHeader = PKTHDR_SetGold;
        balance.dwGold = data->GetGold();
        SENDPACKET(user, &balance, TRUE);
    }

    void SendCredits(User* user)
    {
        PacketCoinAmount balance(COINSHOPHANDLER->GetCoinAmount(user->pcUserData->szAccountName));
        COINSHOPHANDLER->ProcessPacket(user, &balance);
    }

    User* Online(int character)
    {
        const auto shop = shops.find(character);
        auto data = shop == shops.end() ? nullptr : USERDATABYNAME(shop->second.name.c_str());
        auto user = data ? USERDATATOUSER(data) : nullptr;
        return user && user->IsValidAndInGame() && user->iCharacterID == character ? user : nullptr;
    }

    bool IsOnline(int character) { return arrived.count(character) != 0; }

    int ForSale(const Shop& shop)
    {
        int count = 0;
        for (int id : shop.goods) if (id) count += goods[id].ForSale();
        return count;
    }

    void SendShop(User* user, Action action, const Shop& shop)
    {
        const time_t now = time(nullptr);
        Reply reply;
        reply.action = action;
        reply.id = shop.character;
        auto& card = reply.Card();
        card.shop = shop.character;
        card.map = shop.map;
        card.x = shop.x;
        card.z = shop.z;
        card.secondsLeft = shop.IsOpen(now) ? int(shop.closes - now) : 0;
        card.market = shop.market;
        card.online = IsOnline(shop.character);
        Copy(card.title, shop.title);
        Copy(card.seller, shop.name);
        for (int id : shop.goods)
        {
            if (!id) continue;
            const auto& entry = goods[id];
            // A visitor does not see an item before it has a price.
            if (action == Visit && !entry.ForSale() && !entry.display) continue;
            auto& row = reply.Rows<SlotRow>()[reply.count++];
            row = SlotRow{};
            row.id = id;
            row.price = entry.price;
            row.spec = entry.item.eSpecialization;
            row.code = entry.Code();
            row.level = short(entry.item.iLevel);
            row.slot = char(entry.slot);
            row.currency = char(entry.currency);
            row.rarity = char(entry.Rarity());
            row.display = char(entry.display);
            row.count = short(entry.Count());
            ::Item item = entry.item;
            Copy(row.name, NameOf(item));
        }
        reply.total = reply.count;
        Send(user, reply);
    }

    bool Matches(const std::string& text, const std::vector<std::string>& words)
    {
        return std::all_of(words.begin(), words.end(), [&](const std::string& word) { return text.find(word) != std::string::npos; });
    }

    std::vector<std::string> Words(const Request& request)
    {
        std::vector<std::string> words;
        std::string word;
        for (char c : Lower(Clean(request.text, sizeof(request.text))) + " ")
        {
            if (c != ' ') { word += c; continue; }
            if (!word.empty()) words.push_back(word);
            word.clear();
        }
        return words;
    }

    void SendListings(User* user, const Request& request)
    {
        const time_t now = time(nullptr);
        const auto words = Words(request);
        std::vector<const Goods*> found;
        for (const auto& pair : goods)
        {
            const auto& entry = pair.second;
            const auto& shop = shops[entry.character];
            if (!entry.ForSale() || !shop.market || !shop.IsOpen(now) || (request.map && request.map != shop.map) ||
                (request.category != AllItems && CategoryOf(entry.Code()) != request.category) ||
                (request.currency != AnyCurrency && request.currency != entry.currency) ||
                (request.rarity > 0 && request.rarity != entry.Rarity()) ||
                (request.spec == 0 && entry.item.eSpecialization) ||
                // The class flags are numbers, not single bits: Pikeman (3) contains Fighter (2).
                (request.spec > 0 && entry.item.eSpecialization != request.spec) ||
                entry.item.iLevel < request.minLevel || (request.maxLevel > 0 && entry.item.iLevel > request.maxLevel) ||
                (request.currency != AnyCurrency && (entry.price < request.minPrice || (request.maxPrice > 0 && entry.price > request.maxPrice))) ||
                !Matches(entry.words, words)) continue;
            found.push_back(&entry);
        }
        const auto before = [&](const Goods* a, const Goods* b)
        {
            int order = 0;
            if (request.sort == ByName) order = a->words.compare(b->words);
            else if (request.sort == ByLevel) order = a->item.iLevel - b->item.iLevel;
            else if (request.sort == ByPrice)
                order = a->currency != b->currency ? a->currency - b->currency : a->price < b->price ? -1 : a->price > b->price;
            else order = a->listed > b->listed ? -1 : a->listed < b->listed;
            if (request.reversed) order = -order;
            return order ? order < 0 : a->id > b->id;
        };
        std::sort(found.begin(), found.end(), before);

        Reply reply;
        reply.action = Browse;
        reply.id = request.id;
        reply.total = short(min(int(found.size()), SHRT_MAX));
        reply.first = max(short(0), min(request.first, reply.total));
        for (int i = reply.first; i < reply.total && reply.count < Reply::Capacity(Browse); ++i)
        {
            const auto& entry = *found[i];
            const auto& shop = shops[entry.character];
            auto& row = reply.Rows<Row>()[reply.count++];
            row = Row{};
            row.id = entry.id;
            row.shop = shop.character;
            row.x = shop.x;
            row.z = shop.z;
            row.price = entry.price;
            row.spec = entry.item.eSpecialization;
            row.minutes = int(max(time_t(0), now - entry.listed) / 60);
            row.code = entry.Code();
            row.level = short(entry.item.iLevel);
            row.map = short(shop.map);
            row.currency = char(entry.currency);
            row.rarity = char(entry.Rarity());
            row.online = IsOnline(shop.character);
            row.count = short(entry.Count());
            ::Item item = entry.item;
            Copy(row.name, NameOf(item));
            Copy(row.seller, shop.name);
        }
        Send(user, reply);
    }

    // The Players tab shows shops on the Market, the signs in the town every open shop there.
    void SendShops(User* user, Action action, const Request& request, int map)
    {
        const time_t now = time(nullptr);
        const auto words = Words(request);
        std::vector<std::pair<const Shop*, int>> found;
        for (const auto& pair : shops)
        {
            const auto& shop = pair.second;
            if (!shop.IsOpen(now)) continue;
            if (action == Signs ? shop.map != map : !shop.market || (request.map && request.map != shop.map) ||
                !Matches(Lower(shop.name + " " + shop.title), words)) continue;
            if (const int count = ForSale(shop)) found.push_back({&shop, count});
        }
        std::sort(found.begin(), found.end(), [](const auto& a, const auto& b)
            { return a.first->opened != b.first->opened ? a.first->opened > b.first->opened : a.first->character > b.first->character; });

        Reply reply;
        reply.action = action;
        reply.id = action == Signs ? map : request.id;
        reply.total = short(min(int(found.size()), SHRT_MAX));
        reply.first = max(short(0), min(request.first, reply.total));
        for (int i = reply.first; i < reply.total && reply.count < Reply::Capacity(action); ++i)
        {
            const auto& shop = *found[i].first;
            auto& row = reply.Rows<ShopRow>()[reply.count++];
            row = ShopRow{};
            row.shop = shop.character;
            row.x = shop.x;
            row.y = shop.y;
            row.z = shop.z;
            row.minutes = int(max(time_t(0), now - shop.opened) / 60);
            row.items = short(found[i].second);
            row.map = short(shop.map);
            row.online = IsOnline(shop.character);
            if (action == Signs) row.look = shop.look;
            Copy(row.title, shop.title);
            Copy(row.seller, shop.name);
        }
        Send(user, reply);
    }

    void SendSales(User* user)
    {
        Reply reply;
        reply.action = Sales;
        {
            Database db;
            if (!db.Prepare("SELECT TOP 100 ItemCode,ItemName,Price,Fee,Currency,Paid,DATEDIFF(MINUTE,EndedAt,GETDATE()),BuyerName,Item "
                "FROM dbo.MarketItem WHERE CharacterID=? AND State=1 ORDER BY EndedAt DESC,ID DESC")) return;
            db.Bind(1, user->iCharacterID);
            if (!db.Run()) return;
            while (db.Next() && reply.count < Reply::Capacity(Sales))
            {
                auto& row = reply.Rows<SaleRow>()[reply.count++];
                row = SaleRow{};
                row.code = unsigned(db.Int(1));
                Copy(row.name, db.Text(2));
                row.price = db.Int(3);
                row.fee = db.Int(4);
                row.currency = char(db.Int(5));
                row.paid = char(db.Int(6));
                row.minutes = max(0, db.Int(7));
                Copy(row.buyer, db.Text(8));
                ::Item item{};
                db.Read(9, item);
                row.rarity = char(max(1, int(item.eRarity)));
            }
        }
        reply.total = reply.count;
        Send(user, reply);
    }

    // The rows stay in the database, so a loss can still be repaired.
    bool ClearHistory(int character)
    {
        Database db;
        if (!db.Prepare("UPDATE dbo.MarketItem SET State=3 WHERE CharacterID=? AND State=1 AND Paid=1")) return false;
        db.Bind(1, character);
        return db.Run();
    }

    // --- Changes --------------------------------------------------------------

    bool Save(const Shop& shop)
    {
        Database db;
        if (!db.Prepare("UPDATE dbo.MarketStall SET AccountName=?,CharacterName=?,Title=?,OnMarket=?,Map=?,X=?,Y=?,Z=?,"
            "OpenedAt=DATEADD(SECOND,?,GETDATE()),ClosesAt=DATEADD(SECOND,?,GETDATE()),Look=? WHERE CharacterID=?")) return false;
        const time_t now = time(nullptr);
        const int market = shop.market, age = shop.opened ? int(shop.opened - now) : 0,
            left = shop.IsOpen(now) ? int(shop.closes - now) : 0;
        db.Bind(1, shop.account);
        db.Bind(2, shop.name);
        db.Bind(3, shop.title);
        db.Bind(4, market);
        db.Bind(5, shop.map);
        db.Bind(6, shop.x);
        db.Bind(7, shop.y);
        db.Bind(8, shop.z);
        db.Bind(9, age);
        db.Bind(10, left);
        db.Bind(11, shop.look);
        db.Bind(12, shop.character);
        return db.Change();
    }

    Shop* OwnShop(User* user)
    {
        const auto found = shops.find(user->iCharacterID);
        if (found != shops.end())
        {
            found->second.account = user->pcUserData->szAccountName;
            found->second.name = user->pcUserData->szCharacterName;
            return &found->second;
        }
        Shop shop;
        shop.character = user->iCharacterID;
        shop.account = user->pcUserData->szAccountName;
        shop.name = user->pcUserData->szCharacterName;
        shop.title = (shop.name + "'s shop").substr(0, TitleSize - 1);
        {
            Database db;
            if (!db.Prepare("INSERT INTO dbo.MarketStall(CharacterID,AccountName,CharacterName,Title) VALUES(?,?,?,?)")) return nullptr;
            db.Bind(1, shop.character);
            db.Bind(2, shop.account);
            db.Bind(3, shop.name);
            db.Bind(4, shop.title);
            if (!db.Change()) return nullptr;
        }
        return &(shops[shop.character] = shop);
    }

    // The bag must not change while another window works with it.
    const char* Busy(User* user)
    {
        return user->pcUserData->iWarehouseStatus || user->TradeWindowOpen ? "Close the warehouse and trade windows first." : nullptr;
    }

    // The list of the bag has no potions. The server only counts them by kind, as it does for trades.
    bool AddToBag(User* user, ::Item& item)
    {
        if (!IsPotion(item.sItemID.ToInt())) return ITEMSERVER->AddItemInventory(user->pcUserData, &item) != FALSE;
        ITEMSERVER->AddPotion(user->pcUserData, item.sItemID.ToInt(), item.iPotionCount);
        return true;
    }

    bool TakeFromBag(User* user, ::Item& item)
    {
        if (!IsPotion(item.sItemID.ToInt())) return ITEMSERVER->DeleteItemInventory(user->pcUserData, &item) != FALSE;
        // Adding nothing reads the count. Taking too many would set it to zero.
        if (ITEMSERVER->AddPotion(user->pcUserData, item.sItemID.ToInt(), 0) < item.iPotionCount) return false;
        ITEMSERVER->AddPotion(user->pcUserData, item.sItemID.ToInt(), -item.iPotionCount);
        return true;
    }

    std::string Put(User* user, Shop& shop, const Request& request, ::Item& item)
    {
        if (const char* problem = Busy(user)) return problem;
        item.szItemName[sizeof(item.szItemName) - 1] = 0;
        if (const char* problem = Refusal(item)) return problem;
        int slot = request.slot;
        if (slot < 0 || slot >= Slots || shop.goods[slot])
            slot = int(std::find(shop.goods, shop.goods + Slots, 0) - shop.goods);
        if (slot >= Slots) return "Your shop is full.";
        const bool potion = IsPotion(item.sItemID.ToInt());
        if (potion && (item.iPotionCount < 1 || item.iPotionCount > MaxStack))
            return Print("One stack in the shop has 1 to %d potions.", int(MaxStack));
        // Stacks are split and merged, so two of them can have the same checksums.
        if (!potion) for (const auto& pair : goods)
        {
            const auto& other = pair.second.item;
            if (pair.second.Code() == item.sItemID.ToInt() && other.iChk1 == item.iChk1 && other.iChk2 == item.iChk2)
            {
                WARN("Market: '%s' tried to list item %s twice", shop.name.c_str(), item.szItemName);
                return "This item is already in a shop.";
            }
        }
        if (!ITEMSERVER->CheckItemForm(&item))
        {
            WARN("Market: invalid item %s from '%s'", item.szItemName, shop.name.c_str());
            return "This item cannot go to the shop.";
        }
        ::Item kept = item;
        if (potion)
        {
            // The checksums say nothing about what a potion does, so the shop gets a new one from the server.
            auto* definition = ITEMSERVER->FindItemDefByCode(item.sItemID.ToInt());
            if (!definition) return "This item cannot go to the shop.";
            ZeroMemory(&kept, sizeof(kept));
            ITEMSERVER->CreateItem(&kept, definition, EItemSource::PlayerShop);
            kept.iPotionCount = item.iPotionCount;
            ITEMSERVER->ReformItem(&kept);
        }
        if (!TakeFromBag(user, item))
            return potion ? "The server counts fewer of these potions in your inventory. Log in again and try once more." :
                "The server does not have this item in your inventory. Try again in a moment.";

        Goods entry;
        entry.character = shop.character;
        entry.slot = slot;
        entry.listed = time(nullptr);
        entry.item = kept;
        entry.words = Lower(kept.szItemName);
        {
            Database db;
            if (db.Prepare("INSERT INTO dbo.MarketItem(CharacterID,Slot,ItemCode,ItemName,Chk1,Chk2,Item) OUTPUT INSERTED.ID VALUES(?,?,?,?,?,?,?)"))
            {
                const int code = int(item.sItemID.ToInt()), chk1 = int(kept.iChk1), chk2 = int(kept.iChk2);
                const std::string name = kept.szItemName[0] ? NameOf(kept) : "Item";
                db.Bind(1, entry.character);
                db.Bind(2, entry.slot);
                db.Bind(3, code);
                db.Bind(4, name);
                db.Bind(5, chk1);
                db.Bind(6, chk2);
                db.Bind(7, kept);
                if (db.Run() && db.Next()) entry.id = db.Int(1);
            }
        }
        if (!entry.id)
        {
            AddToBag(user, item);
            return "The shop could not be saved. Your item stays in the inventory.";
        }
        goods[entry.id] = entry;
        shop.goods[slot] = entry.id;
        SendItem(user, Take, entry.id, item);
        return "";
    }

    Goods* Own(const Shop& shop, int id)
    {
        const auto found = goods.find(id);
        return found != goods.end() && found->second.character == shop.character ? &found->second : nullptr;
    }

    void Forget(int id)
    {
        const auto found = goods.find(id);
        if (found == goods.end()) return;
        shops[found->second.character].goods[found->second.slot] = 0;
        goods.erase(found);
    }

    std::string TakeBack(User* user, Shop& shop, int id)
    {
        if (const char* problem = Busy(user)) return problem;
        auto* entry = Own(shop, id);
        if (!entry) return "This item is no longer in your shop.";
        ::Item item = entry->item;
        if (!AddToBag(user, item)) return "Your inventory is full.";
        bool done = false;
        {
            Database db;
            if (db.Prepare("UPDATE dbo.MarketItem SET State=2,EndedAt=GETDATE() WHERE ID=? AND State=0"))
            {
                db.Bind(1, id);
                done = db.Change();
            }
        }
        if (!done)
        {
            TakeFromBag(user, item);
            return "The shop could not be saved. Your item stays in it.";
        }
        Forget(id);
        SendItem(user, Give, id, item);
        return "";
    }

    std::string SetPrice(User* user, Shop& shop, const Request& request)
    {
        auto* entry = Own(shop, request.id);
        if (!entry) return "This item is no longer in your shop.";
        const int currency = request.currency == Credits ? Credits : Gold, display = request.display != 0;
        if (request.price < 0) return "This is not a valid price.";
        if (!display && currency == Credits && request.price > MaxCredits)
            return Print("The highest price is %s.", Money(MaxCredits, Credits).c_str());
        if (!display && currency == Credits && shop.market && request.price > 0 && request.price < MinCredits)
            return Print("At least %s on the Market. Raise it, use Gold, or untick On the Market.", Money(MinCredits, Credits).c_str());
        // The gold of one sale always fits into an empty purse.
        const int limit = GoldLimit(user->pcUserData->GetLevel(), int(USERSERVER->GetCharacterTier(user->pcUserData)));
        if (!display && currency == Gold && request.price > limit)
            return Print("Your character can carry %s, so the price cannot be higher.", Money(limit, Gold).c_str());
        {
            Database db;
            if (!db.Prepare("UPDATE dbo.MarketItem SET Price=?,Currency=?,DisplayOnly=?,ListedAt=CASE WHEN Price=0 THEN GETDATE() ELSE ListedAt END "
                "WHERE ID=? AND State=0")) return "The price could not be saved.";
            db.Bind(1, request.price);
            db.Bind(2, currency);
            db.Bind(3, display);
            db.Bind(4, request.id);
            if (!db.Change()) return "The price could not be saved.";
        }
        if (!entry->price) entry->listed = time(nullptr);
        entry->price = request.price;
        entry->currency = currency;
        entry->display = display;
        return "";
    }

    std::string Configure(Shop& shop, const Request& request)
    {
        Shop changed = shop;
        const std::string title = Clean(request.text, sizeof(request.text) - 1);
        if (!title.empty()) changed.title = title;
        changed.market = request.market != 0;
        if (changed.market)
            for (int id : shop.goods)
                if (id && goods[id].ForSale() && goods[id].currency == Credits && goods[id].price < MinCredits)
                    return Print("Items on the Market cost at least %s. Raise the price of %s first.",
                        Money(MinCredits, Credits).c_str(), goods[id].item.szItemName);
        if (!Save(changed)) return "The shop could not be saved.";
        shop = changed;
        return "";
    }

    std::string OpenShop(Shop& shop, const NetRequest& packet)
    {
        const time_t now = time(nullptr);
        if (!ForSale(shop)) return "Give at least one item a price first.";
        for (const auto& pair : shops)
        {
            const auto& other = pair.second;
            if (other.character == shop.character || other.map != packet.map || !other.IsOpen(now) || !ForSale(other)) continue;
            const __int64 x = other.x - packet.x, z = other.z - packet.z;
            if (x * x + z * z < 60 * 60) return Print("You are too close to the shop of %s. Take a few steps.", other.name.c_str());
        }
        Shop changed = shop;
        changed.map = packet.map;
        changed.x = packet.x;
        changed.y = packet.y;
        changed.z = packet.z;
        changed.look = packet.look.Valid() ? packet.look : Look{};
        if (!packet.look.Valid()) WARN("Market: no figure for the shop of %s, the look is not valid", shop.name.c_str());
        changed.opened = now;
        changed.closes = now + OpenHours * 3600;
        if (!Save(changed)) return "The shop could not be saved.";
        shop = changed;
        return "";
    }

    std::string CloseShop(Shop& shop)
    {
        Shop changed = shop;
        changed.closes = 0;
        if (!Save(changed)) return "The shop could not be saved.";
        shop = changed;
        return "";
    }

    std::string Purchase(User* user, const NetRequest& packet)
    {
        const auto& request = packet.request;
        auto data = user->pcUserData;
        if (const char* problem = Busy(user)) return problem;
        const auto found = goods.find(request.id);
        if (found == goods.end()) return "This item is no longer for sale.";
        const Goods entry = found->second;
        const Shop shop = shops[entry.character];
        if (!shop.IsOpen(time(nullptr)) || !entry.ForSale()) return "This item is no longer for sale.";
        if (entry.character == user->iCharacterID) return "This is your own shop.";
        if (entry.price != request.price || entry.currency != request.currency)
            return "The seller has changed the price. Look at it again.";
        const __int64 x = shop.x - packet.x, z = shop.z - packet.z;
        if (shop.map != packet.map || x * x + z * z > __int64(Reach) * Reach) return "Move closer to the shop.";
        if (entry.currency == Gold && data->GetGold() < entry.price) return "You do not have enough Gold.";

        ::Item item = entry.item;
        if (!AddToBag(user, item)) return "Your inventory is full.";
        const int gold = data->GetGold();
        if (entry.currency == Gold) USERSERVER->SubServerUserGold(data, entry.price, WHEREID_PersonalShop);
        const int fee = shop.market ? Fee(entry.price, entry.currency) : 0;
        int result = -1;
        if (entry.currency != Gold || data->GetGold() == gold - entry.price)
        {
            Database db;
            if (db.Prepare("EXEC dbo.MarketBuy ?,?,?,?,?,?,?"))
            {
                const std::string account = data->szAccountName, name = data->szCharacterName;
                db.Bind(1, entry.id);
                db.Bind(2, user->iCharacterID);
                db.Bind(3, account);
                db.Bind(4, name);
                db.Bind(5, entry.price);
                db.Bind(6, entry.currency);
                db.Bind(7, fee);
                if (db.Run() && db.Next()) result = db.Int(1);
            }
        }
        if (result != 0)
        {
            TakeFromBag(user, item);
            if (data->GetGold() < gold) USERSERVER->AddServerUserGold(data, gold - data->GetGold(), WHEREID_PersonalShop);
            if (entry.currency == Gold) SendGold(user);
            return result == 1 ? "This item is no longer for sale." : result == 2 ? "You do not have enough Credits." :
                "The purchase failed. Nothing was charged.";
        }

        const std::string what = NameOf(item);
        Forget(entry.id);
        SendItem(user, Give, entry.id, item);
        if (entry.currency == Gold)
        {
            SendGold(user);
            debts.push_back({entry.id, entry.character, entry.price - fee, what});
        }
        else
        {
            const std::string text = Print("Market %d: %s bought %s from %s for %d", entry.id, data->szCharacterName, what.c_str(), shop.name.c_str(), entry.price);
            COINSHOPHANDLER->SQLCoinLog(data->szAccountName, const_cast<char*>(text.c_str()));
            COINSHOPHANDLER->SQLCoinLog(const_cast<char*>(shop.account.c_str()), const_cast<char*>(text.c_str()));
            SendCredits(user);
        }
        Tell(user, Print("You bought %s for %s.", what.c_str(), Money(entry.price, entry.currency).c_str()));
        if (auto seller = Online(entry.character))
        {
            Tell(seller, Print("%s bought your %s for %s.%s", data->szCharacterName, what.c_str(), Money(entry.price, entry.currency).c_str(),
                fee ? Print(" Market fee: %s.", Money(fee, entry.currency).c_str()).c_str() : ""));
            if (entry.currency == Credits) SendCredits(seller);
            SendShop(seller, Mine, shops[entry.character]);
        }
        SendShop(user, Visit, shops[entry.character]);
        return "";
    }

    void PayDebts(time_t now)
    {
        for (size_t i = 0; i < debts.size();)
        {
            const Debt debt = debts[i];
            auto user = Online(debt.character);
            const auto since = arrived.find(debt.character);
            // Not while the client is still loading the character.
            if (!user || since == arrived.end() || now - since->second < 15 || Busy(user) ||
                user->pcUserData->GetGold() > GoldLimit(user->pcUserData->GetLevel(), int(USERSERVER->GetCharacterTier(user->pcUserData))) - debt.gold)
            {
                ++i;
                continue;
            }
            // Marked first: a sale must never be paid twice.
            {
                Database db;
                if (!db.Prepare("UPDATE dbo.MarketItem SET Paid=1 WHERE ID=? AND State=1 AND Paid=0")) return;
                db.Bind(1, debt.id);
                if (!db.Change())
                {
                    WARN("Market: sale %d could not be marked as paid", debt.id);
                    return;
                }
            }
            debts.erase(debts.begin() + i);
            const int before = user->pcUserData->GetGold();
            USERSERVER->AddServerUserGold(user->pcUserData, debt.gold, WHEREID_PersonalShop);
            if (user->pcUserData->GetGold() != before + debt.gold)
                LOGERROR("Market: sale %d paid %d instead of %d gold to character %d", debt.id, user->pcUserData->GetGold() - before, debt.gold, debt.character);
            SendGold(user);
            Tell(user, Print("You received %s for %s.", Money(debt.gold, Gold).c_str(), debt.item.c_str()));
        }
    }
}

void Handle(User* user, Packet* packet)
{
    const auto& request = *reinterpret_cast<const Request*>(packet);
    if (!GAME_SERVER || !user->IsValidAndInGame() || user->iCharacterID <= 0 || packet->iLength < sizeof(Request)) return;
    if (packet->iLength != RequestSize(request.action)) return;

    // A client asks a few times per second at most.
    static std::unordered_map<int, std::pair<DWORD, int>> recent;
    if (recent.size() > 2000) recent.clear();
    auto& window = recent[user->iCharacterID];
    if (TICKCOUNT - window.first >= 1000) window = {TICKCOUNT, 0};
    if (++window.second > 12) return;

    const auto data = user->pcUserData;
    const int map = user->GetMapID();
    if (!Town(map)) return;
    auto login = NETSERVER->GetLoginServerConnection();
    if (!login) return;
    NetRequest net;
    ZeroMemory(&net, sizeof(net));
    net.iLength = sizeof(net);
    net.iHeader = PKTHDR_NetMarket;
    net.object = data->iID;
    net.character = user->iCharacterID;
    net.map = map;
    net.x = data->sPosition.iX >> 8;
    net.y = data->sPosition.iY >> 8;
    net.z = data->sPosition.iZ >> 8;
    net.request = request;
    if (request.action == Add) net.item = reinterpret_cast<const AddRequest*>(packet)->item;
    if (request.action == Open) net.look = reinterpret_cast<const OpenRequest*>(packet)->look;
    NETSERVER->SendPacket(login->pcSocketData, &net);
}

void HandleNet(SocketData*, NetRequest& packet)
{
    if (!LOGIN_SERVER || packet.iLength != sizeof(packet)) return;
    auto data = USERDATABYID(packet.object);
    auto user = data ? USERDATATOUSER(data) : nullptr;
    if (!user || !user->IsValidAndInGame() || user->iCharacterID != packet.character) return;
    if (!ready) return Tell(user, "The Market is not available right now.", true);

    auto& request = packet.request;
    request.text[sizeof(request.text) - 1] = 0;
    switch (request.action)
    {
        case Browse: return SendListings(user, request);
        case Shops: return SendShops(user, Shops, request, 0);
        case Signs: return SendShops(user, Signs, request, packet.map);
        case Sales: return SendSales(user);
        case ClearSales:
            if (!ClearHistory(user->iCharacterID)) return Tell(user, "The sales history could not be cleared.", true);
            return SendSales(user);
        case Details:
        {
            const auto found = goods.find(request.id);
            if (found == goods.end()) return;
            const auto& shop = shops[found->second.character];
            if (shop.character == packet.character || shop.IsOpen(time(nullptr))) SendItem(user, Details, request.id, found->second.item);
            return;
        }
        case Visit:
        {
            const auto shop = shops.find(request.id);
            if (shop == shops.end() || !shop->second.IsOpen(time(nullptr))) return Tell(user, "This shop is closed.", true);
            return SendShop(user, Visit, shop->second);
        }
        case Buy:
        {
            const int seller = goods.count(request.id) ? goods[request.id].character : 0;
            const std::string problem = Purchase(user, packet);
            if (problem.empty()) return;
            Tell(user, problem, true);
            if (seller) SendShop(user, Visit, shops[seller]);
            return;
        }
        case Mine: case Add: case Remove: case Price: case Settings: case Open: case Close: break;
        default: return;
    }

    auto* shop = OwnShop(user);
    if (!shop) return Tell(user, "Your shop could not be loaded.", true);
    std::string problem;
    if (request.action == Add) problem = Put(user, *shop, request, packet.item);
    else if (request.action == Remove) problem = TakeBack(user, *shop, request.id);
    else if (request.action == Price) problem = SetPrice(user, *shop, request);
    else if (request.action == Settings) problem = Configure(*shop, request);
    else if (request.action == Open)
    {
        problem = OpenShop(*shop, packet);
        if (problem.empty()) Tell(user, Print("Your shop is open for %d hours. You can close the game: your character stays here and keeps selling.", int(OpenHours)));
    }
    else if (request.action == Close) problem = CloseShop(*shop);
    if (!problem.empty()) Tell(user, problem, true);
    SendShop(user, Mine, *shop);
}

void Tick()
{
    if (!LOGIN_SERVER) return;
    const time_t now = time(nullptr);
    if (!ready)
    {
        if (now - tried < 30) return;
        tried = now;
        Load();
        if (!ready) return;
    }

    std::unordered_set<int> here;
    for (int i = 0; i < PLAYERS_MAX; ++i)
    {
        if (!USERSDATA[i].pcSocketData) continue;
        auto user = USERDATATOUSER(&USERSDATA[i]);
        if (user && user->IsValidAndInGame() && user->iCharacterID > 0) here.insert(user->iCharacterID);
    }
    for (auto it = arrived.begin(); it != arrived.end();)
        if (here.count(it->first)) ++it;
        else it = arrived.erase(it);
    for (int character : here) arrived.insert({character, now});

    for (auto& pair : shops)
    {
        auto& shop = pair.second;
        if (!shop.closes || shop.IsOpen(now)) continue;
        shop.closes = 0;        // The database has the time as well
        if (auto user = Online(shop.character)) Tell(user, "Your shop has closed. Your items are still in it.");
    }
    PayDebts(now);
}

bool HoldsProperty(const char* character)
{
    for (const auto& pair : shops)
    {
        const auto& shop = pair.second;
        if (_stricmp(shop.name.c_str(), character)) continue;
        if (std::any_of(shop.goods, shop.goods + Slots, [](int id) { return id != 0; }) ||
            std::any_of(debts.begin(), debts.end(), [&](const Debt& debt) { return debt.character == shop.character; })) return true;
    }
    return false;
}
}
