#include "stdafx.h"
#include "Dex.h"
#include "AutoPlay.h"
#include "HudPanel.h"
#include "SocialWindow.h"
#include <algorithm>
#include <map>
#include <set>

namespace UI { bool DecryptBMP(char* buffer, UINT size); }

namespace Dex
{
namespace
{
using namespace HudPanel;

constexpr int Width = 820, Height = 520, Split = 516;
constexpr int Columns = 2, CardRows = 6;
constexpr DWORD faded = 0xFF7F909C, amber = 0xFFFFCC73, coral = 0xFFFFB6A0;

enum Tab { MapTab, MonsterTab, ItemTab, Tabs };

struct MapEntry
{
    int id = 0;
    std::vector<Link> monsters;
    std::vector<const Npc*> npcs;
};

// Lists that do not change while playing, and what this character has found.
struct Data
{
    std::vector<Link> links;
    std::vector<Npc> npcs;
    std::vector<Monster> monsters;
    std::vector<Item> items;
    std::vector<MapEntry> maps;
    std::map<int, int> monsterAt, mapAt;    // id, index in the list
    std::map<unsigned, int> itemAt;
    std::map<int, int> kills;
    std::set<int> visited;
    std::vector<Found> found;
    bool ready = false;
} data;

struct Details { bool complete = false; MonsterCard monster{}; ItemCard item{}; std::vector<Drop> drops; std::vector<Source> sources; };
std::map<int, Details> monsterDetails, itemDetails;

// One request at a time. The answer to a page asks for the next one.
struct Loader
{
    int action = -1, page = 0, id = 0, misses = 0;
    DWORD sent = 0, progress = 0;
    int list = Progress;        // next list to read; Items is the last
} loader;

struct View
{
    int page = 0, filter = 0, type = 0, selected = -1;   // type: 0 for all, or a type of the item filter
    char search[25] = {};
    std::vector<int> rows;      // indexes of the entries that match
    bool stale = true;
} views[Tabs];

bool open = false, capture = false, dragging = false;
int panelX = -1, panelY = -1, dragX = 0, dragY = 0, scroll = 0, scrollEnd = 0;
Tab tab = MapTab;

// FormatString() shares one buffer between calls, so its results cannot be combined.
std::string Print(const char* format, ...)
{
    char text[128];
    va_list values;
    va_start(values, format);
    _vsnprintf_s(text, _TRUNCATE, format, values);
    va_end(values);
    return text;
}

// --- Pictures -----------------------------------------------------------------

struct Picture { IDirect3DTexture9* color = nullptr; IDirect3DTexture9* grey = nullptr; int w = 0, h = 0; DWORD used = 0; };
std::map<std::string, Picture> pictures;
int loads = 0; // Files still allowed in this frame

void Release(Picture& picture)
{
    if (picture.color) picture.color->Release();
    if (picture.grey) picture.grey->Release();
}

void ReleasePictures()
{
    for (auto& entry : pictures) Release(entry.second);
    pictures.clear();
}

// Shrinks the picture while loading. The HUD draws without mipmaps.
Picture Load(const std::string& path, int size)
{
    Picture picture;
    FILE* file = nullptr;
    if (fopen_s(&file, path.c_str(), "rb") || !file) return picture;
    fseek(file, 0, SEEK_END);
    const long length = ftell(file);
    fseek(file, 0, SEEK_SET);
    std::vector<char> buffer(length > 0 && length < 4 * 1024 * 1024 ? length : 0);
    const bool complete = !buffer.empty() && fread(buffer.data(), 1, buffer.size(), file) == buffer.size();
    fclose(file);
    if (!complete) return picture;
    if (path.size() > 4 && !_stricmp(path.c_str() + path.size() - 4, ".bmp") && !UI::DecryptBMP(buffer.data(), UINT(buffer.size())))
        return picture;
    D3DXIMAGE_INFO info{};
    if (FAILED(D3DXGetImageInfoFromFileInMemory(buffer.data(), UINT(buffer.size()), &info)) || !info.Width || !info.Height) return picture;
    const float scale = min(1.0f, float(size) / float(max(info.Width, info.Height)));
    picture.w = max(1, int(info.Width * scale + 0.5f));
    picture.h = max(1, int(info.Height * scale + 0.5f));
    auto* device = GRAPHICENGINE->GetDevice();
    if (FAILED(D3DXCreateTextureFromFileInMemoryEx(device, buffer.data(), UINT(buffer.size()), picture.w, picture.h, 1, 0,
        D3DFMT_A8R8G8B8, D3DPOOL_MANAGED, scale < 1 ? D3DX_FILTER_TRIANGLE : D3DX_FILTER_NONE, D3DX_FILTER_NONE,
        info.ImageFileFormat == D3DXIFF_BMP ? D3DCOLOR_ARGB(255, 0, 0, 0) : 0, nullptr, nullptr, &picture.color))) return Picture();
    // The same picture without colour, for what has not been found yet.
    if (SUCCEEDED(D3DXCreateTexture(device, picture.w, picture.h, 1, 0, D3DFMT_A8R8G8B8, D3DPOOL_MANAGED, &picture.grey)))
    {
        D3DLOCKED_RECT from{}, to{};
        if (SUCCEEDED(picture.color->LockRect(0, &from, nullptr, D3DLOCK_READONLY)))
        {
            if (SUCCEEDED(picture.grey->LockRect(0, &to, nullptr, 0)))
            {
                for (int y = 0; y < picture.h; ++y)
                {
                    const auto* source = reinterpret_cast<const DWORD*>(static_cast<const char*>(from.pBits) + y * from.Pitch);
                    auto* target = reinterpret_cast<DWORD*>(static_cast<char*>(to.pBits) + y * to.Pitch);
                    for (int x = 0; x < picture.w; ++x)
                    {
                        const DWORD c = source[x];
                        const DWORD light = ((c >> 16 & 255) * 77 + (c >> 8 & 255) * 151 + (c & 255) * 28) >> 8;
                        const DWORD tone = 26 + light * 100 / 255;
                        target[x] = (c & 0xFF000000) | tone << 16 | (tone + 4) << 8 | (tone + 9);
                    }
                }
                picture.grey->UnlockRect(0);
            }
            picture.color->UnlockRect(0);
        }
    }
    return picture;
}

// A few files per frame, so opening a page never stops the game.
const Picture* Find(const std::string& path, int size)
{
    if (path.empty()) return nullptr;
    const std::string key = path + "|" + std::to_string(size);
    auto entry = pictures.find(key);
    if (entry == pictures.end())
    {
        if (loads <= 0) return nullptr;
        --loads;
        if (pictures.size() >= 260)
        {
            auto oldest = pictures.begin();
            for (auto other = pictures.begin(); other != pictures.end(); ++other)
                if (TICKCOUNT - other->second.used > TICKCOUNT - oldest->second.used) oldest = other;
            Release(oldest->second);
            pictures.erase(oldest);
        }
        entry = pictures.emplace(key, Load(path, size)).first;
    }
    entry->second.used = TICKCOUNT;
    return entry->second.color ? &entry->second : nullptr;
}

bool DrawPicture(Rectangle2D box, const std::string& path, bool known)
{
    const auto* picture = Find(path, min(box.iWidth, box.iHeight) > 100 ? max(box.iWidth, box.iHeight) : min(box.iWidth, box.iHeight));
    if (!picture) return false;
    const float fit = min(1.0f, min(float(box.iWidth) / picture->w, float(box.iHeight) / picture->h));
    const int w = int(picture->w * fit), h = int(picture->h * fit);
    UI::ImageRender::Render(known || !picture->grey ? picture->color : picture->grey, box.iX + (box.iWidth - w) / 2,
        box.iY + (box.iHeight - h) / 2, picture->w, picture->h, 0, 0, 0xFFFFFFFF, fit);
    return true;
}

// char\monster\Hopy\hopy.ini -> monster_hopy_hopy.png. In step with portrait_name() in make_pictures.py.
std::string PortraitFile(const char* model)
{
    std::string name = model;
    std::transform(name.begin(), name.end(), name.begin(), [](char c) { return c == '/' ? '\\' : char(tolower((unsigned char)c)); });
    const size_t root = name.find('\\'), dot = name.rfind('.');
    if (root == std::string::npos) return "";
    name = name.substr(root + 1, dot == std::string::npos || dot < root ? std::string::npos : dot - root - 1);
    std::replace(name.begin(), name.end(), '\\', '_');
    return "game\\images\\dex\\" + name + ".png";
}

std::string MapFile(int map)
{
    const auto* table = reinterpret_cast<const BaseMap*>(0x00AD5FD8);
    std::string name = map >= 0 && map < NUM_MAPS ? table[map].szMiniMapFilePath : "";
    const size_t slash = name.find_last_of("\\/"), dot = name.rfind('.');
    if (slash == std::string::npos || dot == std::string::npos || dot < slash) return "";
    name = name.substr(slash + 1, dot - slash - 1);
    std::transform(name.begin(), name.end(), name.begin(), [](char c) { return char(tolower((unsigned char)c)); });
    return "game\\images\\dex\\map_" + name + ".png";
}

std::string ItemFile(unsigned code)
{
    static std::map<unsigned, std::string> files;
    const auto known = files.find(code);
    if (known != files.end()) return known->second;
    const auto* item = ITEMHANDLER->FindItemTableByCode(code);
    return files[code] = item ? std::string("image\\Sinimage\\Items\\") + item->szCategory + "\\it" + item->szInventoryName + ".bmp" : std::string();
}

// --- Lists --------------------------------------------------------------------

const char* MapName(int map)
{
    const char* name = map >= 0 && map < NUM_MAPS ? pszaMapsName[map] : nullptr;
    return name ? name : "Unknown";
}

const Monster* FindMonster(int id)
{
    const auto found = data.monsterAt.find(id);
    return found == data.monsterAt.end() ? nullptr : &data.monsters[found->second];
}

const Item* FindItem(unsigned code)
{
    const auto found = data.itemAt.find(code);
    return found == data.itemAt.end() ? nullptr : &data.items[found->second];
}

const MapEntry* FindMap(int id)
{
    const auto found = data.mapAt.find(id);
    return found == data.mapAt.end() ? nullptr : &data.maps[found->second];
}

int Kills(int monster)
{
    const auto found = data.kills.find(monster);
    return found == data.kills.end() ? 0 : found->second;
}

bool Visited(int map) { return data.visited.count(map) != 0; }

// The levels of the monsters say more than the entry level, which is 1 for most maps.
void Levels(const MapEntry& map, int& low, int& high)
{
    low = high = 0;
    for (const auto& link : map.monsters)
        if (const auto* monster = FindMonster(link.monster))
        {
            if (!low || monster->level < low) low = monster->level;
            high = max(high, int(monster->level));
        }
}

// The order of the Maps tab, read in pairs: left column, right column.
// The first maps are the road from Ricarten on the left and the road from Pillai on the right. Both lead to
// Ruinen Village. From there the world is shared and follows the entry level. A map that is not here goes last.
constexpr int route[] = {
    MAPID_RicartenTown, MAPID_PillaiTown,
    MAPID_GardenOfFreedom, MAPID_RoadToTheWind,
    MAPID_BambooForest, MAPID_ValleyOfTranquility,
    MAPID_AcasiaForest, MAPID_LandOfDusk,
    MAPID_RefugeOfTheAncients, MAPID_ForestOfSpirits,
    MAPID_CastleOfTheLost, MAPID_RuinenVillage,

    MAPID_CursedLand, MAPID_ForgottenLand, MAPID_NaviskoTown, MAPID_Oasis,
    MAPID_BlessCastle, MAPID_Bellatra, MAPID_AncientPrisonF1, MAPID_AncientPrisonF2,
    MAPID_AncientsBattlefield, MAPID_ForbiddenLand, MAPID_MushroomCave, MAPID_BeehiveCave,
    MAPID_AncientPrisonF3, MAPID_DarkSanctuary, MAPID_GreedyLake, MAPID_CursedTempleF1, MAPID_CursedTempleF2,
    MAPID_RailwayOfChaos, MAPID_HeartOfPerum, MAPID_Eura, MAPID_GallubiaValley, MAPID_FrozenSanctuary, MAPID_KelvezuLair,
    MAPID_LandOfChaos, MAPID_LostTemple, MAPID_Atlantis, MAPID_BattleTown, MAPID_EndlessTowerF1, MAPID_EndlessTowerF2,
    MAPID_IceMineF1, MAPID_SecretLaboratory, MAPID_AncientWeapon, MAPID_SeaOfAbyss1, MAPID_HearOfFire, MAPID_SeaOfAbyss2,
    MAPID_EndlessTowerF3, MAPID_MysteryForest1, MAPID_MysteryForest2, MAPID_MysteryForest3,
    MAPID_MysteryDesert1, MAPID_MysteryDesert2, MAPID_MysteryDesert3, MAPID_ForgottenTempleF1, MAPID_ForgottenTempleF2,
    MAPID_AncientDungeonF1, MAPID_AncientDungeonF2, MAPID_AncientDungeonF3, MAPID_CursedTempleF3 };
constexpr int RoadMaps = 12;    // the maps before the roads meet

int RoutePlace(int map) { return int(std::find(std::begin(route), std::end(route), map) - std::begin(route)); }

// The kinds of items in the order of the list. The high half of an item code is its kind, but the game counts
// bracelets and orbs with the jewels, and sheltoms with the armor, so the groups are written out here.
enum ItemGroup { AllItems, Weapons, Armor, Jewelry, OtherItems, ItemGroups };
struct ItemType { ItemGroup group; const char *name, *one; bool byName; unsigned kinds[10]; };
const ItemType itemTypes[] = {
    { Weapons, "Swords", "Sword", false, { 0x0107 } },
    { Weapons, "Axes", "Axe", false, { 0x0101 } },
    { Weapons, "Hammers", "Hammer", false, { 0x0103 } },
    { Weapons, "Scythes", "Scythe", false, { 0x0105 } },
    { Weapons, "Claws", "Claw", false, { 0x0102 } },
    { Weapons, "Bows", "Bow", false, { 0x0106 } },
    { Weapons, "Javelins", "Javelin", false, { 0x0108 } },
    { Weapons, "Daggers", "Dagger", false, { 0x010A } },
    { Weapons, "Staffs", "Staff", false, { 0x0104 } },
    { Weapons, "Phantoms", "Phantom", false, { 0x0109 } },
    { Armor, "Armors", "Armor", false, { 0x0201 } },
    { Armor, "Robes", "Robe", false, { 0x0205 } },
    { Armor, "Shields", "Shield", false, { 0x0204 } },
    { Armor, "Orbs", "Orb", false, { 0x0303 } },
    { Armor, "Bracelets", "Bracelets", false, { 0x0302 } },
    { Armor, "Gauntlets", "Gauntlets", false, { 0x0203 } },
    { Armor, "Boots", "Boots", false, { 0x0202 } },
    { Jewelry, "Amulets", "Amulet", false, { 0x0301 } },
    { Jewelry, "Rings", "Ring", false, { 0x0304, 0x0305 } },
    { Jewelry, "Sheltoms", "Sheltom", false, { 0x0235 } },
    { Jewelry, "Forces", "Force", false, { 0x0306 } },
    { Jewelry, "Gems", "Gem", false, { 0x0313 } },
    { OtherItems, "Potions", "Potion", false, { 0x0402, 0x0401, 0x0403 } },
    { OtherItems, "Crystals", "Crystal", false, { 0x0802 } },
    { OtherItems, "Materials", "Material", false, { 0x0601, 0x0307, 0x0309, 0x0A02 } },
    { OtherItems, "Quest", "Quest item", false, { 0x0803, 0x0701, 0x0804, 0x0901, 0x0902 } },
    { OtherItems, "Siege", "Siege item", false, { 0x080A } },
    { OtherItems, "Premium", "Premium item", true, { 0x080B, 0x080C, 0x080F, 0x0811 } },
    { OtherItems, "Costumes", "Costume", true, { 0x0206, 0x0207, 0x0210, 0x0211 } },
    { OtherItems, "Events", "Event item", true, { 0x0310, 0x0801, 0x0806, 0x0807, 0x0808, 0x0809, 0x080D, 0x080E } } };
constexpr int ItemTypes = int(sizeof(itemTypes) / sizeof(itemTypes[0]));

// The place of an item in the list above, and of its kind within the type. Unknown kinds go last.
int TypeOf(unsigned code, int* place = nullptr)
{
    for (int i = 0; i < ItemTypes; ++i)
        for (int k = 0; k < 10 && itemTypes[i].kinds[k]; ++k)
            if (itemTypes[i].kinds[k] == code >> 16)
            {
                if (place) *place = k;
                return i;
            }
    if (place) *place = 0;
    return ItemTypes;
}

int GroupOf(int type) { return type < ItemTypes ? itemTypes[type].group : OtherItems; }

// By name, with numbers by value: 1H, 12H, 24H.
int CompareNames(const char* a, const char* b)
{
    while (*a && *b)
    {
        if (isdigit((unsigned char)*a) && isdigit((unsigned char)*b))
        {
            char *endA, *endB;
            const unsigned long first = strtoul(a, &endA, 10), second = strtoul(b, &endB, 10);
            if (first != second) return first < second ? -1 : 1;
            a = endA;
            b = endB;
            continue;
        }
        const int first = tolower((unsigned char)*a++), second = tolower((unsigned char)*b++);
        if (first != second) return first - second;
    }
    return int((unsigned char)*a) - int((unsigned char)*b);
}

// Weapons, armor, amulets, rings and sheltoms are listed only if a monster drops them. That leaves out beginner and
// event editions. Forces and gems are mostly made or bought, like the items of the last group.
bool Hidden(const Item& item)
{
    const int kind = item.code >> 16, group = GroupOf(TypeOf(item.code));
    return !item.sources && group != OtherItems && kind != 0x0306 && kind != 0x0313;
}

void SortItems()
{
    std::stable_sort(data.items.begin(), data.items.end(), [](const Item& a, const Item& b)
    {
        int kindA, kindB;
        const int typeA = TypeOf(a.code, &kindA), typeB = TypeOf(b.code, &kindB);
        if (typeA != typeB) return typeA < typeB;
        if (kindA != kindB && GroupOf(typeA) == OtherItems && typeA < ItemTypes && !itemTypes[typeA].byName) return kindA < kindB;
        if (a.level != b.level) return a.level < b.level;
        if (typeA < ItemTypes && itemTypes[typeA].byName)
        {
            const int order = CompareNames(a.name, b.name);
            if (order) return order < 0;
        }
        return a.code < b.code;
    });
}

void BuildLists()
{
    data.items.erase(std::remove_if(data.items.begin(), data.items.end(), Hidden), data.items.end());
    SortItems();
    data.monsterAt.clear();
    data.itemAt.clear();
    data.mapAt.clear();
    data.maps.clear();
    for (size_t i = 0; i < data.monsters.size(); ++i) data.monsterAt[data.monsters[i].id] = int(i);
    for (size_t i = 0; i < data.items.size(); ++i) data.itemAt[data.items[i].code] = int(i);
    std::map<int, MapEntry> maps;
    for (const auto& link : data.links) maps[link.map].monsters.push_back(link);
    for (const auto& npc : data.npcs) maps[npc.map].npcs.push_back(&npc);
    for (auto& entry : maps)
    {
        entry.second.id = entry.first;
        std::stable_sort(entry.second.monsters.begin(), entry.second.monsters.end(), [](const Link& a, const Link& b)
        {
            const auto *first = FindMonster(a.monster), *second = FindMonster(b.monster);
            return (first ? first->level : 0) < (second ? second->level : 0);
        });
        data.maps.push_back(entry.second);
    }
    std::stable_sort(data.maps.begin(), data.maps.end(), [](const MapEntry& a, const MapEntry& b)
    {
        const int placeA = RoutePlace(a.id), placeB = RoutePlace(b.id);
        if (placeA != placeB) return placeA < placeB;
        int lowA, lowB, high;
        Levels(a, lowA, high);
        Levels(b, lowB, high);
        return lowA < lowB;
    });
    for (size_t i = 0; i < data.maps.size(); ++i) data.mapAt[data.maps[i].id] = int(i);
    if (!views[ItemTab].search[0]) views[ItemTab].filter = Weapons;
    data.ready = true;
    for (auto& view : views) view.stale = true;
}

bool Contains(const char* text, const char* part)
{
    const std::string whole(text), piece(part);
    return std::search(whole.begin(), whole.end(), piece.begin(), piece.end(), [](char a, char b)
        { return tolower((unsigned char)a) == tolower((unsigned char)b); }) != whole.end();
}

const char* filterNames[Tabs][5] = {
    { "All", "Visited", "Missing" }, { "All", "Found", "Missing", "Bosses" }, { "All", "Weapons", "Armor", "Jewelry", "Other" } };

bool BossMonster(int id)
{
    const auto* monster = FindMonster(id);
    if (monster && monster->boss) return true;
    for (const auto& link : data.links) if (link.monster == id && (link.flags & Boss)) return true;
    return false;
}

// Hides maps without moving a road to the other column: the shorter road is filled up with empty places (-1).
void KeepRoads(std::vector<int>& rows)
{
    std::vector<int> road[Columns], result;
    size_t next = 0;
    for (; next < rows.size(); ++next)
    {
        const int place = RoutePlace(data.maps[rows[next]].id);
        if (place >= RoadMaps) break;
        road[place % Columns].push_back(rows[next]);
    }
    if (road[0].empty() || road[1].empty()) return;
    for (size_t i = 0; i < max(road[0].size(), road[1].size()); ++i)
        for (const auto& side : road) result.push_back(i < side.size() ? side[i] : -1);
    result.insert(result.end(), rows.begin() + next, rows.end());
    rows = result;
}

// The items have a second row of filters below the first one. It takes the place of one row of cards.
int PerPage() { return Columns * (tab == ItemTab && views[ItemTab].filter ? CardRows - 1 : CardRows); }

void Filter()
{
    auto& view = views[tab];
    if (!view.stale || !data.ready) return;
    view.stale = false;
    view.rows.clear();
    const auto matches = [&view](const char* name) { return !view.search[0] || Contains(name, view.search); };
    const auto add = [&view](size_t i) { view.rows.push_back(int(i)); };
    if (tab == MapTab)
    {
        for (size_t i = 0; i < data.maps.size(); ++i)
            if (matches(MapName(data.maps[i].id)) && (!view.filter || Visited(data.maps[i].id) == (view.filter == 1))) add(i);
        if (!view.search[0]) KeepRoads(view.rows);
    }
    else if (tab == MonsterTab)
    {
        for (size_t i = 0; i < data.monsters.size(); ++i)
        {
            const int id = data.monsters[i].id;
            if (matches(data.monsters[i].name) && (!view.filter || (view.filter == 3 ? BossMonster(id) : (Kills(id) > 0) == (view.filter == 1)))) add(i);
        }
    }
    else for (size_t i = 0; i < data.items.size(); ++i)
    {
        const int type = TypeOf(data.items[i].code);
        if (matches(data.items[i].name) && (!view.filter || GroupOf(type) == view.filter) && (!view.type || type == view.type - 1)) add(i);
    }
    view.page = max(0, min(view.page, (int(view.rows.size()) - 1) / PerPage()));
}

// --- Server -------------------------------------------------------------------

void Ask(int action, int id, int page)
{
    loader.action = action;
    loader.id = id;
    loader.page = page;
    loader.sent = TICKCOUNT;
    Request request;
    request.action = short(action);
    request.page = short(page);
    request.id = id;
    SENDPACKETG(reinterpret_cast<Packet*>(&request), TRUE);
}

void Update()
{
    if (!SOCKETG || !SOCKETG->bConnected) return;
    if (loader.action >= 0)
    {
        if (TICKCOUNT - loader.sent < 4000) return;
        ++loader.misses;
        loader.action = -1;
    }
    if (loader.list <= Items) return Ask(loader.list, 0, 0);
    if (tab == MonsterTab && Kills(views[MonsterTab].selected))
    {
        const int id = views[MonsterTab].selected;
        if (!monsterDetails[id].complete) return Ask(MonsterInfo, id, 0);
    }
    if (views[ItemTab].selected > 0 && tab == ItemTab)
    {
        const int id = views[ItemTab].selected;
        if (!itemDetails[id].complete) return Ask(ItemInfo, id, 0);
    }
    if (TICKCOUNT - loader.progress >= 5000) Ask(Progress, 0, 0);
}

template <class T> void Append(std::vector<T>& list, const Reply& reply)
{
    if (reply.page == 0) list.clear();
    list.insert(list.end(), reply.Rows<T>(), reply.Rows<T>() + reply.count);
}

template <class T> void Terminate(std::vector<T>& list) { for (auto& row : list) row.name[sizeof(row.name) - 1] = 0; }

// --- Drawing ------------------------------------------------------------------

Rectangle2D Box()
{
    if (panelX < 0 || panelY < 0)
    {
        panelX = (RESOLUTION_WIDTH - Width) / 2;
        panelY = (RESOLUTION_HEIGHT - Height) / 2;
    }
    KeepVisible(panelX, panelY, Width, Height);
    return {panelX, panelY, Width, Height};
}

bool Available()
{
    return Game::GetGameMode() == GAMEMODE_InGame && UNITDATA && UNITDATA->iID && !MESSAGEBOX->IsOpen() && !INPUTBOX->IsOpen();
}

int CaptionFont()
{
    static const int font = FONTHANDLER->CreateFont("Arial", 14, 0, FALSE, FALSE, -1);
    return font;
}

// Measuring is slow, so each shortened text is kept.
const char* Fit(int font, const std::string& text, int width)
{
    static std::map<std::string, std::string> kept;
    if (kept.size() > 4000) kept.clear();
    auto& entry = kept[text + "|" + std::to_string(font * 1000 + width)];
    if (entry.empty()) entry = Shorten(font, text, width);
    return entry.c_str();
}

std::string Percent(float chance)
{
    if (chance < 0) return "Quest";
    if (chance >= 10) return Print("%.0f%%", chance);
    if (chance >= 1) return Print("%.1f%%", chance);
    if (chance >= 0.01f) return Print("%.2f%%", chance);
    return "< 0.01%";
}

std::string Range(float low, float high, const char* format)
{
    const std::string first = Print(format, low);
    return low == high ? first : first + " - " + Print(format, high);
}

void Select(Tab target, int id)
{
    tab = target;
    views[target].selected = id;
    scroll = 0;
}

void Plate(Rectangle2D r)
{
    Fill(r, 0xFF6B5640);
    Fill({r.iX + 1, r.iY + 1, r.iWidth - 2, r.iHeight - 2}, 0xFF0D151C);
}

void AskSearch()
{
    static int target;
    target = tab;
    auto& field = views[tab].search;
    INPUTBOX->SetTitle("Dex");
    INPUTBOX->SetDescription("Name to look for, or empty for all:");
    INPUTBOX->SetTextMode(sizeof(field) - 1);
    if (field[0]) INPUTBOX->SetValue(field);
    INPUTBOX->SetEvent([](const UIEventArgs&) {
        if (!INPUTBOX->GetType()) return;
        strncpy_s(views[target].search, INPUTBOX->GetText().c_str(), _TRUNCATE);
        views[target].page = 0;
        views[target].stale = true;
        // A name is looked for in all items. A category can still be picked after that.
        if (target == ItemTab && views[target].search[0]) views[target].filter = views[target].type = 0;
    });
    INPUTBOX->Show();
}

struct Card { std::string picture, name, note; int id; bool known; DWORD noteColor; };

Card CardFor(int index)
{
    if (tab == MapTab)
    {
        const auto& map = data.maps[index];
        const bool known = Visited(map.id);
        int low, high;
        Levels(map, low, high);
        return {MapFile(map.id), MapName(map.id), !known ? "Not visited yet" : high ? "Monsters Lv " + Range(float(low), float(high), "%.0f") :
            Print("%d NPCs", int(map.npcs.size())), map.id, known, muted};
    }
    if (tab == MonsterTab)
    {
        const auto& monster = data.monsters[index];
        const int kills = Kills(monster.id);
        return {PortraitFile(monster.model), monster.name, Print("Lv %d  -  %s", int(monster.level),
            (kills ? Print("%d defeated", kills) : "Not defeated yet").c_str()), monster.id, kills > 0, BossMonster(monster.id) ? coral : muted};
    }
    const auto& item = data.items[index];
    std::string note = item.level ? Print("Lv %d", int(item.level)) : std::string();
    const int type = TypeOf(item.code);
    if (!views[ItemTab].type && type < ItemTypes) note = itemTypes[type].one + (note.empty() ? "" : "  -  " + note);
    else
    {
        if (!note.empty()) note += "  -  ";
        note += item.sources ? Print("%d monster%s", int(item.sources), item.sources == 1 ? "" : "s") : "Not dropped";
    }
    return {ItemFile(item.code), item.name, note, int(item.code), true, muted};
}

void ListSide(int x, int y, bool click)
{
    auto& view = views[tab];
    const char* names[] = { "Maps", "Monsters", "Items" };
    for (int i = 0; i < Tabs; ++i)
    {
        const Rectangle2D box(x + 18 + i * 92, y + 58, 88, 28);
        if (!click) TabButton(box, names[i], tab == i);
        else if (Hover(box)) { tab = Tab(i); scroll = 0; return; }
    }

    // How much has been found, or the number of items.
    if (!click && data.ready)
    {
        if (tab == ItemTab)
        {
            Filter();
            Caption({x + 310, y + 58, 190, 28}, Print("%d item%s", int(view.rows.size()), view.rows.size() == 1 ? "" : "s").c_str(), muted, DT_RIGHT);
        }
        else
        {
            int found = 0;
            const int total = tab == MapTab ? int(data.maps.size()) : int(data.monsters.size());
            if (tab == MapTab) { for (const auto& map : data.maps) found += Visited(map.id); }
            else for (const auto& monster : data.monsters) found += Kills(monster.id) > 0;
            Caption({x + 310, y + 62, 190, 18}, Print("%d of %d discovered", found, total).c_str(), found == total ? mint : muted, DT_RIGHT);
            Fill({x + 330, y + 82, 170, 5}, trackColor);
            if (total && found) Fill({x + 330, y + 82, max(2, 170 * found / total), 5}, mint);
        }
    }

    const Rectangle2D search(x + 18, y + 94, 168, 26), clear(x + 162, y + 94, 24, 26);
    if (!click)
    {
        Plate(search);
        Caption({search.iX + 8, search.iY, 134, 26}, view.search[0] ? Fit(CaptionFont(), view.search, 134) : "Search by name...",
            view.search[0] ? pale : Hover(search) ? muted : faded);
        if (view.search[0]) Caption(clear, "x", Hover(clear) ? 0xFFFFFFFF : muted, DT_CENTER);
    }
    else if (view.search[0] && Hover(clear)) { view.search[0] = 0; view.page = 0; view.stale = true; return; }
    else if (Hover(search)) { AskSearch(); return; }
    int count = 0;
    while (count < 5 && filterNames[tab][count]) ++count;
    const int wide = (310 - (count - 1) * 4) / count;
    for (int i = 0; i < count; ++i)
    {
        const Rectangle2D box(x + 192 + i * (wide + 4), y + 94, wide, 26);
        if (!click) Chip(box, filterNames[tab][i], view.filter == i);
        else if (Hover(box)) { view.filter = i; view.type = 0; view.page = 0; view.stale = true; return; }
    }
    int cards = y + 128;
    if (tab == ItemTab && view.filter)
    {
        static const int across[ItemGroups] = { 1, 6, 4, 6, 5 };
        const int perRow = across[view.filter], each = (484 - (perRow - 1) * 4) / perRow;
        int place = 0;
        for (int type = -1; type < ItemTypes; ++type)
        {
            if (type >= 0 && itemTypes[type].group != view.filter) continue;
            const Rectangle2D box(x + 18 + place % perRow * (each + 4), y + 126 + place / perRow * 28, each, 24);
            ++place;
            if (!click) Chip(box, type < 0 ? "All" : itemTypes[type].name, view.type == type + 1);
            else if (Hover(box)) { view.type = type + 1; view.page = 0; view.stale = true; return; }
        }
        cards = y + 130 + (place + perRow - 1) / perRow * 28;
    }

    Filter();
    if (!data.ready)
    {
        if (!click) Label({x + 18, y + 250, Split - 36, 30}, loader.misses > 1 ? "The server did not answer. Trying again..." : "Opening the Dex...", muted, true);
        return;
    }
    if (view.rows.empty() && !click) Label({x + 18, y + 250, Split - 36, 30}, "Nothing matches.", muted, true);
    for (int i = 0; i < PerPage(); ++i)
    {
        const int row = view.page * PerPage() + i;
        if (row >= int(view.rows.size())) break;
        if (view.rows[row] < 0) continue;
        const Rectangle2D box(x + 18 + i % Columns * 244, cards + i / Columns * 56, 240, 52);
        const auto card = CardFor(view.rows[row]);
        if (click)
        {
            if (Hover(box)) { Select(tab, card.id); return; }
            continue;
        }
        const bool selected = card.id == view.selected;
        if (selected) Rounded({box.iX - 1, box.iY - 1, box.iWidth + 2, box.iHeight + 2}, 0xFF9C7440);
        Rounded(box, selected ? 0xFF3A2C1C : Hover(box) ? rowHover : card.known ? rowColor : 0xFF16242F);
        Fill({box.iX + 4, box.iY + 4, 44, 44}, card.known ? 0xFF0D1A25 : 0xFF0F181F);
        DrawPicture({box.iX + 5, box.iY + 5, 42, 42}, card.picture, card.known);
        Label({box.iX + 56, box.iY + 6, 180, 22}, Fit(TextFont(), card.name, 178), card.known ? gold : faded);
        Caption({box.iX + 56, box.iY + 27, 180, 18}, card.note.c_str(), card.known ? card.noteColor : 0xFF667680);
    }

    const int pages = max(1, (int(view.rows.size()) + PerPage() - 1) / PerPage());
    const Rectangle2D back(x + 372, y + 474, 32, 32), next(x + 468, y + 474, 32, 32);
    if (!click)
    {
        Caption({x + 18, y + 474, 340, 32}, tab == MapTab ? "Visit a map to add it to your Dex." : tab == MonsterTab ?
            "Defeat a monster, alone or in a party, to add it." : "Select an item to see where it drops.");
        PlateButton(back, "<", SlateButton, view.page > 0);
        PlateButton(next, ">", SlateButton, view.page + 1 < pages);
        Label({x + 404, y + 474, 64, 32}, Print("%d / %d", view.page + 1, pages).c_str(), pale, true);
    }
    else if (Hover(back) && view.page > 0) --view.page;
    else if (Hover(next) && view.page + 1 < pages) ++view.page;
}

// The details are one scrolling list below a heading with the picture.
struct Line
{
    enum Type { Heading, Value, Entry, Text } type;
    std::string left, right, picture;
    Tab target = Tabs;
    int id = 0;
    bool known = true;
    DWORD color = pale;
};

int LineHeight(const Line& line) { return line.type == Line::Heading ? 28 : line.type == Line::Entry ? 32 : 20; }

void Heading(std::vector<Line>& lines, const std::string& text, const std::string& note = "")
{
    lines.push_back({Line::Heading, text, note});
}

void Value(std::vector<Line>& lines, const char* name, const std::string& value) { lines.push_back({Line::Value, name, value}); }

void MonsterLine(std::vector<Line>& lines, int id, const std::string& right, short flags = 0)
{
    const auto* monster = FindMonster(id);
    if (!monster) return;
    Line line{Line::Entry, monster->name, right, PortraitFile(monster->model), MonsterTab, id, Kills(id) > 0};
    if (flags & Boss) line.color = coral;
    lines.push_back(line);
}

void FoundOn(std::vector<Line>& lines, int monster)
{
    Heading(lines, "Where it lives");
    const size_t first = lines.size();
    for (const auto& map : data.maps)
        for (const auto& link : map.monsters)
            if (link.monster == monster)
                lines.push_back({Line::Entry, MapName(map.id), link.flags & Boss ? "Boss" : link.flags & Minion ? "With a boss" : "",
                    MapFile(map.id), MapTab, map.id, Visited(map.id)});
    if (lines.size() == first) lines.push_back({Line::Text, "Nowhere right now."});
}

const char* TypeName(int type)
{
    switch (type)
    {
        case MONSTERTYPE_Undead: return "Undead";
        case MONSTERTYPE_Mutant: return "Mutant";
        case MONSTERTYPE_Demon: return "Demon";
    }
    return "Normal";
}

void ItemLines(std::vector<Line>& lines, const Details& details)
{
    static const struct { int kind; const char* name; const char* format; } rows[] = {
        {ReqLevel, "Level", "%.0f"}, {ReqStrength, "Strength", "%.0f"}, {ReqSpirit, "Spirit", "%.0f"}, {ReqTalent, "Talent", "%.0f"},
        {ReqAgility, "Agility", "%.0f"}, {ReqHealth, "Health", "%.0f"}, {AttackSpeed, "Weapon speed", "%.0f"},
        {AttackRange, "Range", "%.0f"}, {Critical, "Critical", "%.0f%%"}, {AttackRating, "Attack rating", "%.0f"},
        {Defense, "Defense", "%.0f"}, {Absorb, "Absorb", "%.1f"}, {Block, "Block", "%.1f%%"}, {MoveSpeed, "Movement speed", "%.1f"},
        {Organic, "Organic", "%.0f"}, {Fire, "Fire", "%.0f"}, {Frost, "Frost", "%.0f"}, {Lightning, "Lightning", "%.0f"},
        {Poison, "Poison", "%.0f"}, {AddHP, "Added HP", "%.0f"}, {AddMP, "Added MP", "%.0f"}, {AddSTM, "Added STM", "%.0f"},
        {RegenHP, "HP regen", "%.1f"}, {RegenMP, "MP regen", "%.1f"}, {RegenSTM, "STM regen", "%.1f"}, {HealHP, "HP recovery", "%.0f"},
        {HealMP, "MP recovery", "%.0f"}, {HealSTM, "STM recovery", "%.0f"}, {Potions, "Potion slots", "%.0f"},
        {Integrity, "Integrity", "%.0f"}, {Weight, "Weight", "%.0f"} };
    const auto& card = details.item;
    const auto find = [&card](int kind) -> const Stat*
    {
        for (int i = 0; i < card.stats; ++i) if (card.stat[i].kind == kind) return &card.stat[i];
        return nullptr;
    };
    bool needs = false, stats = false;
    for (const auto& row : rows)
    {
        const bool requirement = row.kind <= ReqHealth;
        if (!requirement && !stats)
        {
            stats = true;
            Heading(lines, "Stats");
            if (const auto* weak = find(DamageLow))
            {
                const auto* best = find(DamageHigh);
                Value(lines, "Attack power", Range(weak->low, weak->high, "%.0f") + (best ? "  to  " + Range(best->low, best->high, "%.0f") : ""));
            }
        }
        const auto* stat = find(row.kind);
        if (!stat) continue;
        if (requirement && !needs) { needs = true; Heading(lines, "Requirements"); }
        Value(lines, row.name, Range(stat->low, stat->high, row.format));
    }
    if (lines.back().type == Line::Heading) lines.pop_back();
    if (card.classes)
    {
        Heading(lines, "Specializations");
        std::string names;
        for (int job = 1; job <= 10; ++job)
            if (card.classes >> job & 1)
            {
                const std::string name = GetCharacterClassStringByFlag(CharacterClassToClassFlag(ECharacterClass(job)));
                if (!names.empty() && FONTHANDLER->GetWidthText(CaptionFont(), (names + ", " + name).c_str(), int(names.size() + name.size()) + 2) > 240)
                {
                    lines.push_back({Line::Text, names + ","});
                    names.clear();
                }
                names += (names.empty() ? "" : ", ") + name;
            }
        lines.push_back({Line::Text, names});
    }
}

// Rebuilt only when the selection or its data changes.
struct Shown { Tab tab = Tabs; int id = 0; bool ready = false, complete = false, known = false; size_t found = 0; int kills = 0; std::vector<Line> lines; } shown;

const std::vector<Line>& Lines(int id, bool known, bool complete)
{
    const size_t found = data.visited.size() * 1000 + data.kills.size();
    if (shown.tab == tab && shown.id == id && shown.complete == complete && shown.known == known && shown.found == found &&
        shown.kills == Kills(id)) return shown.lines;
    shown = Shown();
    shown.tab = tab;
    shown.id = id;
    shown.complete = complete;
    shown.known = known;
    shown.found = found;
    shown.kills = Kills(id);
    auto& lines = shown.lines;
    if (tab == MapTab)
    {
        const auto* map = FindMap(id);
        if (!map || !known) return lines;
        if (!map->monsters.empty())
        {
            int defeated = 0;
            for (const auto& link : map->monsters) defeated += Kills(link.monster) > 0;
            Heading(lines, "Monsters", Print("%d of %d defeated", defeated, int(map->monsters.size())));
            for (const auto& link : map->monsters)
            {
                const auto* monster = FindMonster(link.monster);
                MonsterLine(lines, link.monster, Print("%sLv %d", link.flags & Boss ? "Boss  " : "", monster ? int(monster->level) : 0), link.flags);
            }
        }
        if (!map->npcs.empty())
        {
            Heading(lines, "NPCs", Print("%d", int(map->npcs.size())));
            for (const auto* npc : map->npcs) lines.push_back({Line::Entry, npc->name, "", PortraitFile(npc->model)});
        }
    }
    else if (tab == MonsterTab)
    {
        if (known && complete)
        {
            const auto& details = monsterDetails[id];
            const auto& card = details.monster;
            Heading(lines, "Details");
            Value(lines, "HP", FormatNumber(card.hp));
            Value(lines, "Experience", FormatNumber(card.exp));
            Value(lines, "Attack power", Range(float(card.damageMin), float(card.damageMax), "%.0f"));
            Value(lines, "Attack rating", FormatNumber(card.attackRating));
            Value(lines, "Defense", FormatNumber(card.defense));
            Value(lines, "Absorb", FormatNumber(card.absorb));
            Value(lines, "Block", Print("%d%%", card.block));
            static const struct { int index; const char* name; } elements[] = {
                {0, "Organic resistance"}, {2, "Fire resistance"}, {3, "Ice resistance"}, {4, "Lightning resistance"}, {5, "Poison resistance"} };
            for (const auto& element : elements)
                if (card.element[element.index]) Value(lines, element.name, Print("%d%%", int(card.element[element.index])));
            Heading(lines, "Drops", details.drops.empty() && card.goldChance <= 0 ? "" : "Chance per kill");
            if (card.goldChance > 0)
            {
                Line line{Line::Entry, Print("Gold  %s", Range(float(card.goldMin), float(card.goldMax), "%.0f").c_str()),
                    Percent(card.goldChance), "game\\images\\dex\\gold.png"};
                line.color = amber;
                lines.push_back(line);
            }
            for (const auto& drop : details.drops)
                if (const auto* item = FindItem(drop.code))
                    lines.push_back({Line::Entry, item->name, Percent(drop.chance), ItemFile(drop.code), ItemTab, int(drop.code)});
            if (lines.back().type == Line::Heading) lines.push_back({Line::Text, "Nothing."});
        }
        if (!known || complete) FoundOn(lines, id);
    }
    else if (complete)
    {
        const auto& details = itemDetails[id];
        ItemLines(lines, details);
        Heading(lines, "Dropped by", details.sources.empty() ? "" : "Chance per kill");
        for (const auto& source : details.sources) MonsterLine(lines, source.monster, Percent(source.chance), BossMonster(source.monster) ? Boss : 0);
        if (details.sources.empty()) lines.push_back({Line::Text, "No monster drops it."});
        // The maps where any of those monsters live.
        std::set<int> monsters;
        for (const auto& source : details.sources) monsters.insert(source.monster);
        if (!monsters.empty())
        {
            Heading(lines, "Maps");
            for (const auto& map : data.maps)
            {
                int here = 0;
                for (const auto& link : map.monsters) here += int(monsters.count(link.monster));
                if (here && map.id != MAPID_Bellatra && map.id != MAPID_BlessCastle)
                    lines.push_back({Line::Entry, MapName(map.id), Print("%d monster%s", here, here == 1 ? "" : "s"), MapFile(map.id), MapTab, map.id, Visited(map.id)});
            }
        }
    }
    return lines;
}

void DetailSide(int x, int y, bool click)
{
    const int id = views[tab].selected, wide = 272;
    if (!data.ready) return;
    std::string name, first, second, picture;
    bool known = true, complete = true;
    if (tab == MapTab && FindMap(id))
    {
        const auto* map = FindMap(id);
        int low, high;
        Levels(*map, low, high);
        known = Visited(id);
        name = MapName(id);
        picture = MapFile(id);
        first = known ? "Visited" : "Not visited yet";
        if (GetMapLevel(id) > 1) second = Print("Entry level %d", GetMapLevel(id));
    }
    else if (tab == MonsterTab && FindMonster(id))
    {
        const auto* monster = FindMonster(id);
        known = Kills(id) > 0;
        name = monster->name;
        picture = PortraitFile(monster->model);
        first = Print("Level %d%s", int(monster->level), BossMonster(id) ? "  -  Boss" : "");
        const auto details = monsterDetails.find(id);
        complete = details != monsterDetails.end() && details->second.complete;
        second = known ? Print("%d defeated", Kills(id)) : "Not defeated yet";
        if (known && complete) first += Print("  -  %s", TypeName(details->second.monster.type));
    }
    else if (tab == ItemTab && FindItem(id))
    {
        const auto* item = FindItem(id);
        const auto details = itemDetails.find(id);
        complete = details != itemDetails.end() && details->second.complete;
        name = item->name;
        picture = ItemFile(id);
        const int type = TypeOf(item->code);
        first = type < ItemTypes ? itemTypes[type].one : "";
        if (item->level) first += Print("%sLevel %d", first.empty() ? "" : "  -  ", int(item->level));
        if (complete && details->second.item.primary > 0)
            second = GetCharacterClassStringByFlag(CharacterClassToClassFlag(ECharacterClass(details->second.item.primary)));
    }
    else
    {
        if (!click)
        {
            DrawArt(DexIcon, x + wide / 2 - 18, y + 196);
            Label({x, y + 238, wide, 24}, tab == MapTab ? "Select a map" : tab == MonsterTab ? "Select a monster" : "Select an item", muted, true);
        }
        return;
    }

    // Maps are wider than portraits, and their names are longer.
    const Rectangle2D art(x, y + 52, wide, 150);
    if (!click)
    {
        Plate(art);
        if (!DrawPicture({art.iX + 4, art.iY + 4, art.iWidth - 8, art.iHeight - 8}, picture, known))
            DrawArt(DexIcon, art.iX + wide / 2 - 18, art.iY + 57, 0xFF46505A);
        Serif({x, y + 204, wide, 24}, Fit(SerifFont(17), name, wide), known ? gold : 0xFF9AA8B0, 17, DT_CENTER);
        Caption({x, y + 226, wide, 18}, (first + (first.empty() || second.empty() ? "" : "  -  ") + second).c_str(), known ? mint : faded, DT_CENTER);
    }
    int top = y + 248;
    const int bottom = y + Height - 14;
    if (!known)
    {
        if (!click)
        {
            Caption({x, top, wide, 18}, tab == MapTab ? "Visit this map to see its" : "Defeat this monster to see its", muted, DT_CENTER);
            Caption({x, top + 17, wide, 18}, tab == MapTab ? "monsters and NPCs." : "stats and drops.", muted, DT_CENTER);
        }
        top += 40;
    }
    else if (!complete)
    {
        if (!click) Caption({x, top + 20, wide, 18}, "Reading...", muted, DT_CENTER);
        return;
    }
    const auto& lines = Lines(id, known, complete);

    // Whole lines only, because nothing here clips.
    const auto last = [&](int from) { int at = from, used = top; while (at < int(lines.size()) && used + LineHeight(lines[at]) <= bottom) used += LineHeight(lines[at++]); return at; };
    scrollEnd = 0;
    while (last(scrollEnd) < int(lines.size())) ++scrollEnd;
    scroll = max(0, min(scroll, scrollEnd));
    const int text = scrollEnd ? wide - 10 : wide;
    int at = top;
    for (int i = scroll; i < last(scroll); ++i)
    {
        const auto& line = lines[i];
        const Rectangle2D row(x, at, text, LineHeight(line));
        at += LineHeight(line);
        const bool link = line.target != Tabs;
        if (click)
        {
            if (link && Hover(row)) { Select(line.target, line.id); return; }
            continue;
        }
        if (line.type == Line::Heading)
        {
            Label({x, row.iY + 4, text, 20}, line.left.c_str(), amber);
            if (!line.right.empty()) Caption({x, row.iY + 4, text, 20}, line.right.c_str(), muted, DT_RIGHT);
            Fill({x, row.iY + 25, text, 1}, 0xFF6B5640);
        }
        else if (line.type == Line::Value)
        {
            Caption({x + 4, row.iY, 130, 20}, line.left.c_str(), muted);
            Caption({x + 100, row.iY, text - 104, 20}, line.right.c_str(), pale, DT_RIGHT);
        }
        else if (line.type == Line::Text) Caption({x + 4, row.iY, text - 8, 20}, line.left.c_str(), pale);
        else
        {
            if (link && Hover(row)) Fill({x, row.iY, text, 31}, 0x6029475A);
            Fill({x + 2, row.iY + 2, 28, 28}, 0xFF0D151C);
            DrawPicture({x + 3, row.iY + 3, 26, 26}, line.picture, line.known);
            const int side = line.right.empty() ? 0 : 82;
            Caption({x + 38, row.iY, text - 44 - side, 32}, Fit(CaptionFont(), line.left, text - 44 - side), line.known ? line.color : faded);
            if (side) Caption({x + text - side - 4, row.iY, side, 32}, line.right.c_str(), line.known ? muted : faded, DT_RIGHT);
        }
    }
    if (!click && scrollEnd)
    {
        const int room = bottom - top, bar = max(24, room * int(last(scroll) - scroll) / int(lines.size()));
        Fill({x + wide - 5, top, 5, room}, trackColor);
        Fill({x + wide - 5, top + (room - bar) * scroll / scrollEnd, 5, bar}, 0xFF6B5640);
    }
}

void Panel(bool click)
{
    const auto box = Box();
    if (!click)
    {
        Frame(box, "Dex");
        DrawClose(box);
    }
    else if (Hover(CloseButton(box))) { Close(); return; }
    else if (Hover({box.iX, box.iY, box.iWidth, 44}))
    {
        dragging = true;
        dragX = MOUSEHANDLER->GetPosition()->iX - box.iX;
        dragY = MOUSEHANDLER->GetPosition()->iY - box.iY;
        return;
    }
    if (click && !Hover({box.iX, box.iY, Split, Height})) return DetailSide(box.iX + Split + 14, box.iY, true);
    ListSide(box.iX, box.iY, click);
    if (!click) DetailSide(box.iX + Split + 14, box.iY, false);
}
}

bool IsOpen() { return open; }

void Toggle()
{
    if (open) { Close(); return; }
    QUESTBOOKHANDLER->Close();
    SocialWindow::Close();
    AutoPlay::ClosePanels();
    if (COINHANDLER->GetWindow()->IsOpen()) COINHANDLER->GetWindow()->Close();
    open = true;
    loader.misses = 0;
    loader.progress = TICKCOUNT - 5000;
    // Start with the map the character is on.
    if (views[MapTab].selected < 0 && UNITDATA) views[MapTab].selected = MAP_ID;
}

void Close()
{
    open = capture = dragging = false;
}

bool DrawItem(Rectangle2D box, unsigned code)
{
    // Render() only counts the files of a frame while the Dex is open.
    static DWORD frame = 0;
    if (!open && frame != TICKCOUNT)
    {
        frame = TICKCOUNT;
        loads = 3;
    }
    return DrawPicture(box, ItemFile(code), true);
}

void LeaveWorld()
{
    Close();
    ReleasePictures();
    data = Data();
    loader = Loader();
    monsterDetails.clear();
    itemDetails.clear();
    for (auto& view : views) view = View();
    shown = Shown();
    tab = MapTab;
    scroll = 0;
}

void Render()
{
    // Stays behind the search prompt.
    if (!open || !(Available() || (INPUTBOX->IsOpen() && !MESSAGEBOX->IsOpen()))) return;
    if (dragging && !MouseDown()) dragging = false;
    Update();
    loads = 6;
    Panel(false);
}

void Receive(const Reply& reply)
{
    // Late answers to an older question are dropped.
    if (reply.action != loader.action || reply.page != loader.page || reply.id != loader.id) return;
    loader.action = -1;
    loader.misses = 0;
    switch (reply.action)
    {
        case Progress: Append(data.found, reply); break;
        case Links: Append(data.links, reply); break;
        case Npcs:
            Append(data.npcs, reply);
            Terminate(data.npcs);
            for (auto& npc : data.npcs) npc.model[sizeof(npc.model) - 1] = 0;
            break;
        case Monsters:
            Append(data.monsters, reply);
            Terminate(data.monsters);
            for (auto& monster : data.monsters) monster.model[sizeof(monster.model) - 1] = 0;
            break;
        case Items:
            Append(data.items, reply);
            Terminate(data.items);
            break;
        case MonsterInfo:
            monsterDetails[reply.id].monster = reply.Card<MonsterCard>();
            Append(monsterDetails[reply.id].drops, reply);
            break;
        case ItemInfo:
            itemDetails[reply.id].item = reply.Card<ItemCard>();
            Append(itemDetails[reply.id].sources, reply);
            break;
    }
    if (reply.page + 1 < reply.pages) return Ask(reply.action, reply.id, reply.page + 1);
    if (reply.action == Progress)
    {
        loader.progress = TICKCOUNT;
        const size_t before = data.visited.size() * 1000 + data.kills.size();
        for (const auto& row : data.found)
            if (row.kind == MapKind) data.visited.insert(row.id);
            else if (row.kind == MonsterKind) data.kills[row.id] = row.amount;
        if (before != data.visited.size() * 1000 + data.kills.size())
            for (auto& view : views) view.stale = true;
    }
    else if (reply.action == MonsterInfo) monsterDetails[reply.id].complete = true;
    else if (reply.action == ItemInfo) itemDetails[reply.id].complete = true;
    if (reply.action == loader.list && ++loader.list > Items) BuildLists();
}

bool OnMouseClick(CMouse* mouse)
{
    const auto event = mouse->GetEvent();
    if (event == EMouseEvent::ClickUpL && capture) { capture = dragging = false; return true; }
    if (!open || !Available() || !Hover(Box())) return false;
    if (event == EMouseEvent::ClickDownL)
    {
        capture = true;
        Panel(true);
    }
    return true;
}

bool OnMouseScroll(CMouse* mouse)
{
    if (!open || !Available()) return false;
    const auto box = Box();
    if (!Hover(box)) return false;
    const int steps = mouse->GetDistance();
    if (Hover({box.iX + Split, box.iY, box.iWidth - Split, box.iHeight})) scroll = max(0, min(scroll - steps * 2, scrollEnd));
    else
    {
        auto& view = views[tab];
        view.page = max(0, min(view.page - steps, (int(view.rows.size()) - 1) / PerPage()));
    }
    return true;
}

void OnMouseMove(CMouse*)
{
    if (!open || !dragging) return;
    panelX = MOUSEHANDLER->GetPosition()->iX - dragX;
    panelY = MOUSEHANDLER->GetPosition()->iY - dragY;
    KeepVisible(panelX, panelY, Width, Height);
}

bool OnKeyPress(CKeyboard* keyboard)
{
    if (!open || keyboard->GetEvent() != EKeyboardEvent::KeyDown || keyboard->GetKey() != VK_ESCAPE || INPUTBOX->IsOpen()) return false;
    Close();
    return true;
}
}
