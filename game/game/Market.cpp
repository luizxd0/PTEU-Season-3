#include "stdafx.h"
#include "Market.h"
#include "AutoPlay.h"
#include "Dex.h"
#include "HudPanel.h"
#include "QuestNavigator.h"
#include "ShopFigure.h"
#include "SocialWindow.h"
#include <algorithm>
#include <map>

namespace Market
{
namespace
{
using namespace HudPanel;

constexpr int Width = 820, Height = 520, Left = 18, Wide = Width - 2 * Left;
constexpr DWORD faded = 0xFF7F909C, amber = 0xFFFFCC73, coral = 0xFFFFB6A0, line = 0xFF4A3E30, brass = 0xFF8A6B45,
    dark = 0xFF0C1114, chosen = 0xFF33281A, sky = 0xFFA9D4F5;

enum Page { MarketPage, MapPage, StallPage, VisitPage };
enum Menu { NoMenu, FilterMenu, CurrencyMenu, TownMenu };
enum Question { NoQuestion, AskOpen, AskBuy, AskClear };

bool open = false, capture = false, dragging = false;
int panelX = -1, panelY = -1, dragX = 0, dragY = 0;
Page page = MarketPage;
Menu menu = NoMenu;
Question question = NoQuestion;
bool clicking = false;          // The same code draws the panel and finds what was clicked

// What a place on the map or a waypoint leads to.
struct Place
{
    int shop = 0, map = 0, x = 0, z = 0, id = 0, price = 0, level = 0, count = 1;
    unsigned code = 0;
    char currency = Gold, rarity = 1, online = 0;
    std::string seller, title, item;
};

// The list of the Market. Rows arrive in parts while scrolling.
struct List
{
    std::vector<Row> items;
    std::vector<ShopRow> shops;
    int total = -1, scroll = 0, selected = 0, number = 0;
    DWORD asked = 0;
    int askedFirst = -1;
};
List lists[2];
int tab = 0;                    // 0 for items, 1 for players
Request filter;
char playerSearch[TitleSize] = {};

struct Stall
{
    ShopCard card{};
    std::vector<SlotRow> slots;
    int selected = 0;           // listing
    bool ready = false;
    DWORD asked = 0, received = 0;
};
Stall mine, other;
bool salesTab = false, salesReady = false;
std::vector<SaleRow> sales;
int salesScroll = 0;
DWORD salesAsked = 0;

Place place;
std::vector<ShopRow> signs, signsArriving;
int signsMap = -1;
DWORD signsAsked = 0;
int homeMap = -1;               // the town in which the server has told about the own shop
DWORD homeAsked = 0;
struct Sign { Rectangle2D box, body; int shop, x, z; };
std::vector<Sign> drawnSigns;
int selectedShop = 0;           // The one under the mouse

DWORD busy = 0;                 // A change was sent and is not answered yet
int priceFor = 0;               // Ask for the price of this item as soon as it is in the shop

std::map<int, ItemData> tips;   // Complete items by listing
std::map<int, DWORD> tipsAsked;

std::string Print(const char* format, ...)
{
    char text[200];
    va_list values;
    va_start(values, format);
    _vsnprintf_s(text, _TRUNCATE, format, values);
    va_end(values);
    return text;
}

std::string Number(__int64 value)
{
    std::string text = std::to_string(value < 0 ? -value : value);
    for (int at = int(text.size()) - 3; at > 0; at -= 3) text.insert(at, ",");
    return value < 0 ? "-" + text : text;
}

std::string Money(int amount, int currency)
{
    return Number(amount) + (currency == Credits ? amount == 1 ? " Credit" : " Credits" : " Gold");
}

// What one potion of a stack costs.
std::string Each(int price, int count, int currency)
{
    if (count <= 1 || price <= 0) return "";
    const double each = double(price) / count;
    return (each >= 100 || price % count == 0 ? Number(__int64(each + 0.5)) : Print(each >= 1 ? "%.1f" : "%.2f", each)) +
        (currency == Credits ? " Credits each" : " Gold each");
}

const char* TownName(int map) { return map == MAPID_RicartenTown ? "Ricarten" : map == MAPID_PillaiTown ? "Pillai" : "-"; }

DWORD RarityColor(int rarity)
{
    static const DWORD colors[] = { 0xFFE4EAEC, 0xFFE4EAEC, 0xFF9FE3A4, 0xFF9FB2FF, 0xFFE3A6F7, 0xFFFFAB7D };
    return colors[max(0, min(rarity, 5))];
}

DWORD RarityPlate(int rarity)
{
    static const DWORD colors[] = { 0, 0, 0xFF245A37, 0xFF24346F, 0xFF52286A, 0xFF703A1C };
    return colors[max(0, min(rarity, 5))];
}

struct Spec { int job; const char* name; };
const Spec specs[] = {
    { CHARACTERCLASS_Fighter, "FS" }, { CHARACTERCLASS_Knight, "KS" }, { CHARACTERCLASS_Archer, "AS" }, { CHARACTERCLASS_Assassin, "ASS" },
    { CHARACTERCLASS_Atalanta, "ATA" }, { CHARACTERCLASS_Magician, "MG" }, { CHARACTERCLASS_Mechanician, "MS" },
    { CHARACTERCLASS_Priestess, "PRS" }, { CHARACTERCLASS_Pikeman, "PS" }, { CHARACTERCLASS_Shaman, "SH" } };

int FlagOf(const Spec& spec) { return int(CharacterClassToClassFlag(ECharacterClass(spec.job))); }

const Spec* SpecOf(int flag)
{
    for (const auto& spec : specs) if (flag && FlagOf(spec) == flag) return &spec;
    return nullptr;
}

std::string Age(int minutes)
{
    if (minutes < 60) return Print("%dm", max(1, minutes));
    if (minutes < 48 * 60) return Print("%dh", minutes / 60);
    return Print("%dd", minutes / (24 * 60));
}

int CaptionFont()
{
    static const int font = FONTHANDLER->CreateFont("Arial", 14, 0, FALSE, FALSE, -1);
    return font;
}

// Measuring is slow, so the results are kept.
const char* Fit(int font, const std::string& text, int width)
{
    static std::map<std::string, std::string> kept;
    if (kept.size() > 3000) kept.clear();
    auto& entry = kept[text + "|" + std::to_string(font * 1000 + width)];
    if (entry.empty()) entry = Shorten(font, text, width);
    return entry.c_str();
}

int Measure(int font, const std::string& text)
{
    static std::map<std::string, int> kept;
    if (kept.size() > 3000) kept.clear();
    const auto key = text + "|" + std::to_string(font);
    const auto found = kept.find(key);
    if (found != kept.end()) return found->second;
    return kept[key] = FONTHANDLER->GetWidthText(font, text.c_str(), int(text.size()));
}

// --- Messages -----------------------------------------------------------------

void Say(const std::string& text, bool bad)
{
    ChatGame::AddChatBoxText(const_cast<char*>(("> " + text).c_str()), bad ? CHATCOLOR_Error : CHATCOLOR_Global);
    TITLEBOX("%s", text.c_str());
}

void Send(const Request& request)
{
    if (!SOCKETG || !SOCKETG->bConnected) return;
    Request copy = request;
    SENDPACKETG(reinterpret_cast<Packet*>(&copy), TRUE);
}

void Ask(Action action, int id = 0)
{
    Request request;
    request.action = action;
    request.id = id;
    Send(request);
}

// One change at a time, so an answer always belongs to the last one.
bool Change(const Request& request)
{
    if (busy && TICKCOUNT - busy < 5000) return false;
    busy = max(DWORD(1), DWORD(TICKCOUNT));
    Send(request);
    return true;
}

bool Change(Action action, int id = 0)
{
    Request request;
    request.action = action;
    request.id = id;
    return Change(request);
}

void ChangeSettings(const char* title, bool market)
{
    Request request;
    request.action = Settings;
    request.market = market;
    strncpy_s(request.text, title, _TRUNCATE);
    Change(request);
}

void ChangePrice(const SlotRow& slot, int price, int currency, bool display)
{
    Request request;
    request.action = Price;
    request.id = slot.id;
    request.price = price;
    request.currency = char(currency);
    request.display = display;
    Change(request);
}

void AskList(int first)
{
    auto& list = lists[tab];
    Request request = filter;
    request.action = tab ? Shops : Browse;
    if (tab) strncpy_s(request.text, playerSearch, _TRUNCATE);
    if (request.currency == AnyCurrency) request.minPrice = request.maxPrice = 0;
    request.first = short(first);
    request.id = list.number;
    list.askedFirst = first;
    list.asked = max(DWORD(1), DWORD(TICKCOUNT));
    Send(request);
}

void NewList()
{
    static int number = 0;
    auto& list = lists[tab];
    list = List();
    list.number = ++number;
    AskList(0);
}

const SlotRow* Selected(const Stall& stall)
{
    for (const auto& slot : stall.slots) if (slot.id == stall.selected) return &slot;
    return nullptr;
}

const SlotRow* SlotAt(const Stall& stall, int index)
{
    for (const auto& slot : stall.slots) if (slot.slot == index) return &slot;
    return nullptr;
}

float DistanceTo(int map, int x, int z)
{
    if (!UNITDATA || map != MAP_ID) return 1e9f;
    const float dx = UNITDATA->sPosition.iX / 256.0f - x, dz = UNITDATA->sPosition.iZ / 256.0f - z;
    return sqrtf(dx * dx + dz * dz);
}

void VisitShop(int shop)
{
    if (UNITDATA && shop == mine.card.shop && mine.ready) { ShowStall(); return; }
    AutoPlay::ClosePanels();
    SocialWindow::Close();
    other = Stall();
    other.card.shop = shop;
    other.asked = TICKCOUNT;
    page = VisitPage;
    open = true;
    Ask(Visit, shop);
    PacketCoinAmount credits;
    COINHANDLER->ProcessPacket(&credits);
}

// --- Prompts ------------------------------------------------------------------

template <class Done> void Prompt(const char* title, const char* hint, const std::string& value, int limit, Done done)
{
    INPUTBOX->SetTitle(const_cast<char*>(title));
    INPUTBOX->SetDescription(const_cast<char*>(hint));
    INPUTBOX->SetTextMode(limit);
    if (!value.empty()) INPUTBOX->SetValue(const_cast<char*>(value.c_str()));
    INPUTBOX->SetEvent([done](const UIEventArgs&) {
        if (INPUTBOX->GetType()) done(INPUTBOX->GetText());
    });
    INPUTBOX->Show();
}

// 1500000, 1,500,000, 1500k, 1.5m and 1.5kk are the same amount. -1 if it is none.
int Amount(const std::string& text)
{
    std::string digits;
    double scale = 1;
    int points = 0;
    for (char c : text)
    {
        c = char(tolower((unsigned char)c));
        if (isdigit((unsigned char)c)) { if (scale > 1) return -1; digits += c; }
        else if (c == 'k') scale *= 1000;
        else if (c == 'm') scale *= 1000000;
        else if (c == '.') { digits += c; ++points; }
        else if (c != ',' && c != ' ') return -1;
    }
    if (digits.empty() || digits == ".") return -1;
    // Points in a plain number separate the thousands.
    if (scale == 1 || points > 1) digits.erase(std::remove(digits.begin(), digits.end(), '.'), digits.end());
    const double amount = atof(digits.c_str()) * scale + 0.5;
    return amount >= 0 && amount < 2000000000.0 ? int(amount) : -1;
}

void AskPrice(const SlotRow& slot, int currency)
{
    static std::string hint;
    hint = Print("%s: price%s in %s. You can write 250k or 1.5m.", slot.name, slot.count > 1 ? " for all" : "", currency == Credits ? "Credits" : "Gold");
    const int id = slot.id;
    Prompt("Price", hint.c_str(), slot.price && slot.currency == currency ? std::to_string(slot.price) : "", 13, [id, currency](const std::string& text)
    {
        const int price = Amount(text);
        if (price <= 0) { Say("This is not a valid price.", true); return; }
        for (const auto& slot : mine.slots) if (slot.id == id) ChangePrice(slot, price, currency, false);
    });
}

// --- Items --------------------------------------------------------------------

// The normal item window, read from the server once per listing.
void Tooltip(int id, int x, int y)
{
    if (menu || question || dragging || ITEMHANDLER->GetMouseItem()->bValid) return;
    const auto found = tips.find(id);
    if (found == tips.end())
    {
        auto& asked = tipsAsked[id];
        if (asked && TICKCOUNT - asked < 2000) return;
        asked = max(DWORD(1), DWORD(TICKCOUNT));
        Ask(Details, id);
        return;
    }
    found->second.sPosition.iX = x;
    found->second.sPosition.iY = y;
    ITEMHANDLER->ShowItemInfo(&found->second, FALSE);
}

// Why an item cannot go to the bag, or null.
const char* NoRoom(int id, unsigned code, int count)
{
    auto* table = ITEMHANDLER->FindItemTableByCode(code);
    if (!table) return "Your game does not know this item. Update it first.";
    const auto tip = tips.find(id);
    const auto& weight = UNITDATA->sCharacterData.sWeight;
    if (IsPotion(code))
    {
        // Every potion weighs 1. The new ones join a stack in the bag.
        if (weight.sCur + count > weight.sMax) return "You cannot carry more weight.";
        for (int i = 0; i < INVENTORY_DATACOUNT; ++i)
            if (INVENTORYITEMS[i].bValid && !INVENTORYITEMS[i].iItemSlot && unsigned(INVENTORYITEMS[i].sItem.sItemID.ToInt()) == code) return nullptr;
    }
    else if (weight.sCur + (tip == tips.end() ? table->sItem.iWeight : tip->second.sItem.iWeight) > weight.sMax) return "You cannot carry more weight.";
    if (!CHARACTERGAME->CheckInventorySpace(table) && !AutoPlay::FitsOtherPage(table)) return "Your inventory is full.";
    return nullptr;
}

// The game marks a held item with every equipment slot it passes over, also with one it does not fit. Only an
// item in the bag can be worn.
bool Worn(const ItemData* item) { return item->iItemSlot && item != ITEMHANDLER->GetMouseItem(); }

// The stacks of one kind of potion: in the hand, on both pages of the bag and last in the belt.
std::vector<ItemData*> StacksOf(unsigned code)
{
    std::vector<ItemData*> stacks, belt;
    const auto add = [&](ItemData* data)
    {
        if (data->bValid && unsigned(data->sItem.sItemID.ToInt()) == code) (Worn(data) ? belt : stacks).push_back(data);
    };
    add(ITEMHANDLER->GetMouseItem());
    for (int i = 0; i < INVENTORY_DATACOUNT; ++i) add(INVENTORYITEMS + i);
    for (int i = 0; i < INVENTORY_DATACOUNT; ++i) add(TEMPINVENTORYITEMS + i);
    stacks.insert(stacks.end(), belt.begin(), belt.end());
    return stacks;
}

void SendAdd(const ::Item& item, int slot)
{
    if (!mine.ready) return;
    if (int(mine.slots.size()) >= Slots) { Say("Your shop is full.", true); return; }
    if (busy && TICKCOUNT - busy < 5000) return;
    busy = max(DWORD(1), DWORD(TICKCOUNT));
    AddRequest request;
    request.request.length = sizeof(request);
    request.request.action = Add;
    request.request.slot = char(slot);
    CopyMemory(&request.item, &item, sizeof(request.item));
    if (SOCKETG && SOCKETG->bConnected) SENDPACKETG(reinterpret_cast<Packet*>(&request), TRUE);
}

// The figure at the shop looks like the character does now.
void SendOpen()
{
    if (busy && TICKCOUNT - busy < 5000) return;
    busy = max(DWORD(1), DWORD(TICKCOUNT));
    OpenRequest request;
    request.request.length = sizeof(request);
    request.request.action = Open;
    request.look = ShopFigure::Own();
    if (SOCKETG && SOCKETG->bConnected) SENDPACKETG(reinterpret_cast<Packet*>(&request), TRUE);
}

// A stack in the hand goes to the shop as it is. For one in the bag the player chooses how many.
void Put(ItemData* item, int slot)
{
    if (!mine.ready) return;
    const unsigned code = item->sItem.sItemID.ToInt();
    const bool potion = IsPotion(code);
    if (Worn(item)) { Say(potion ? "Take the potions out of the belt first." : "Take the item off first.", true); return; }
    if (const char* problem = Refusal(item->sItem)) { Say(problem, true); return; }
    if (int(mine.slots.size()) >= Slots) { Say("Your shop is full.", true); return; }
    if (!potion || item->sItem.iPotionCount <= 1 || item == ITEMHANDLER->GetMouseItem()) { SendAdd(item->sItem, slot); return; }
    static std::string hint;
    hint = Print("How many %ss for one slot of the shop?", item->sItem.szItemName);
    ::Item chosen;
    CopyMemory(&chosen, &item->sItem, sizeof(chosen));
    Prompt("Potions", hint.c_str(), std::to_string(min(item->sItem.iPotionCount, int(MaxStack))), 7, [chosen, code, slot](const std::string& text)
    {
        // Some may be gone by now.
        int have = 0;
        for (const auto* stack : StacksOf(code)) if (!Worn(stack)) have += stack->sItem.iPotionCount;
        const int count = Amount(text), most = min(have, int(MaxStack));
        if (count < 1 || count > most) { Say(most ? Print("You can put 1 to %s of them in the shop.", Number(most).c_str()) : "You no longer have these potions.", true); return; }
        ::Item part;
        CopyMemory(&part, &chosen, sizeof(part));
        part.iPotionCount = count;
        SendAdd(part, slot);
    });
}

// A mark on the held item would take off what is worn in that slot.
void Discard(ItemData* item)
{
    if (item == ITEMHANDLER->GetMouseItem()) item->iItemSlot = 0;
    ITEMHANDLER->DeleteItem(item);
}

// Takes exactly the number the server took. The stack itself may have changed since it was sent.
void RemovePotions(::Item& wanted)
{
    int left = wanted.iPotionCount;
    auto stacks = StacksOf(wanted.sItemID.ToInt());
    std::stable_partition(stacks.begin(), stacks.end(), [&](const ItemData* data)
        { return !Worn(data) && data->sItem.iChk1 == wanted.iChk1 && data->sItem.iChk2 == wanted.iChk2; });
    if (!stacks.empty()) PLAYMINISOUND(stacks.front()->iInvItemSound);
    for (auto* stack : stacks)
    {
        const int taken = min(left, stack->sItem.iPotionCount);
        if (taken <= 0) continue;
        left -= taken;
        stack->sItem.iPotionCount -= taken;
        if (!stack->sItem.iPotionCount) Discard(stack);
    }
    ITEMHANDLER->ValidateInventoryItems();
    ITEMHANDLER->ResetInventoryItemChecksum();
    CALLT(0x004AE430, 0x035EBB20);  // Count the potions again
    CHARACTERGAME->UpdateWeight();
    SAVE;
}

// The server keeps the item in the shop now.
void RemoveFromBag(const ::Item& item, int id)
{
    ::Item wanted;
    CopyMemory(&wanted, &item, sizeof(wanted));
    priceFor = id;
    if (IsPotion(wanted.sItemID.ToInt())) { RemovePotions(wanted); return; }
    const auto same = [&wanted](ItemData* data)
    {
        return data->bValid && data->sItem.sItemID.ToInt() == wanted.sItemID.ToInt() && data->sItem.iChk1 == wanted.iChk1 && data->sItem.iChk2 == wanted.iChk2;
    };
    ItemData* found = same(ITEMHANDLER->GetMouseItem()) ? ITEMHANDLER->GetMouseItem() : nullptr;
    for (int i = 0; i < INVENTORY_DATACOUNT && !found; ++i)
        if (same(INVENTORYITEMS + i)) found = INVENTORYITEMS + i;
        else if (same(TEMPINVENTORYITEMS + i)) found = TEMPINVENTORYITEMS + i;
    if (found)
    {
        PLAYMINISOUND(found->iInvItemSound);
        Discard(found);
        CHARACTERGAME->UpdateWeight();
        SAVE;
    }
}

void TakeBack(const SlotRow& slot)
{
    if (const char* problem = NoRoom(slot.id, slot.code, slot.count)) { Say(problem, true); return; }
    Change(Remove, slot.id);
}

// --- Drawing ------------------------------------------------------------------

Rectangle2D Box()
{
    if (panelX < 0 || panelY < 0)
    {
        panelX = (RESOLUTION_WIDTH - Width) / 2;
        // The bag stays visible below the window.
        panelY = max(FrameMargin, min((RESOLUTION_HEIGHT - Height) / 2, RESOLUTION_HEIGHT - Height - 230));
    }
    KeepVisible(panelX, panelY, Width, Height);
    return {panelX, panelY, Width, Height};
}

bool Available()
{
    return Game::GetGameMode() == GAMEMODE_InGame && UNITDATA && UNITDATA->iID && !MESSAGEBOX->IsOpen() && !INPUTBOX->IsOpen();
}

bool Press(Rectangle2D box) { return clicking && Hover(box); }

void Plate(Rectangle2D r, DWORD border = line, DWORD fill = dark)
{
    if (clicking) return;
    Fill(r, border);
    Fill({r.iX + 1, r.iY + 1, r.iWidth - 2, r.iHeight - 2}, fill);
}

void Text(Rectangle2D r, const char* text, DWORD color = pale, int align = DT_LEFT) { if (!clicking) Caption(r, text, color, align); }
void Text(Rectangle2D r, const std::string& text, DWORD color = pale, int align = DT_LEFT) { Text(r, text.c_str(), color, align); }

// A flat button with a thin frame.
bool Flat(Rectangle2D r, const char* text, bool active = false, bool enabled = true, DWORD color = pale)
{
    if (!clicking)
    {
        Plate(r, active || (enabled && Hover(r)) ? brass : line, active ? chosen : enabled && Hover(r) ? 0xFF1B2226 : dark);
        Caption(r, text, enabled ? color : 0xFF5E6B73, DT_CENTER);
    }
    return enabled && Press(r);
}

bool Metal(Rectangle2D r, const char* text, ArtId art, bool enabled = true)
{
    if (!clicking) PlateButton(r, text, art, enabled);
    return enabled && Press(r);
}

// Tabs look like buttons. The one that is not open is darker.
bool PlateTab(Rectangle2D r, const char* text, bool active)
{
    if (!clicking)
    {
        PlateButton(r, text, BrownButton);
        if (!active && !Hover(r)) Fill({r.iX + 2, r.iY + 2, r.iWidth - 4, r.iHeight - 4}, 0x70000000);
    }
    return Press(r);
}

bool Check(Rectangle2D r, const char* text, bool checked)
{
    if (!clicking)
    {
        const Rectangle2D box(r.iX, r.iY + (r.iHeight - 14) / 2, 14, 14);
        Plate(box, Hover(r) ? gold : brass, 0xFF090D10);
        if (checked)
        {
            for (int i = 0; i < 3; ++i) Fill({box.iX + 3 + i, box.iY + 6 + i, 1, 3}, mint);
            for (int i = 0; i < 5; ++i) Fill({box.iX + 6 + i, box.iY + 7 - i, 1, 3}, mint);
        }
        Caption({r.iX + 20, r.iY, r.iWidth - 20, r.iHeight}, text, pale);
    }
    return Press(r);
}

void Coin(int x, int y, int currency) { if (!clicking) DrawArt(currency == Credits ? CreditIcon : GoldIcon, x, y); }

// An amount with its icon in front, ending at the right edge. Returns the left edge.
int AmountRight(int right, int y, __int64 amount, int currency, DWORD color = 0)
{
    const std::string text = Number(amount);
    const int width = Measure(CaptionFont(), text);
    if (!color) color = currency == Credits ? sky : gold;
    Text({right - width - 2, y, width + 4, 18}, text, color);
    Coin(right - width - 20, y + 2, currency);
    return right - width - 20;
}

void SpecIcon(int flag, int x, int y, int size)
{
    if (const auto* spec = SpecOf(flag)) Portrait(spec->job, x, y, float(size));
}

void Scrollbar(int x, int y, int height, int position, int shown, int total)
{
    if (clicking) return;
    Fill({x, y, 8, height}, trackColor);
    if (total <= shown) return;
    const int bar = max(24, height * shown / total);
    Fill({x, y + (height - bar) * position / (total - shown), 8, bar}, 0xFF3F5573);
}

struct Sums { __int64 listed[2] = {}, fee[2] = {}; int count = 0; };

Sums Totals()
{
    Sums sums;
    for (const auto& slot : mine.slots)
    {
        if (slot.display || slot.price <= 0) continue;
        const int currency = slot.currency == Credits;
        ++sums.count;
        sums.listed[currency] += slot.price;
        if (mine.card.market) sums.fee[currency] += Fee(slot.price, slot.currency);
    }
    return sums;
}

int SecondsLeft(const Stall& stall)
{
    return max(0, stall.card.secondsLeft - int((TICKCOUNT - stall.received) / 1000));
}

std::string TimeLeft(int seconds)
{
    return seconds >= 3600 ? Print("%d h", (seconds + 3599) / 3600) : Print("%d min", max(1, seconds / 60));
}

// --- Slots of a shop ----------------------------------------------------------

constexpr int Columns = 10, Pitch = 78, RowPitch = 108, SlotWide = 58, SlotTall = 80;

Rectangle2D SlotBox(int index)
{
    const auto box = Box();
    return {box.iX + Left + 12 + index % Columns * Pitch, box.iY + 124 + index / Columns * RowPitch, SlotWide, SlotTall};
}

int SlotUnder()
{
    for (int i = 0; i < Slots; ++i) if (Hover(SlotBox(i))) return i;
    return -1;
}

void SlotGrid(Stall& stall, bool own)
{
    const auto box = Box();
    Plate({box.iX + Left, box.iY + 114, Wide, 332}, line, 0xFF0B0F12);
    for (int i = 0; i < Slots; ++i)
    {
        const auto at = SlotBox(i);
        const auto* slot = SlotAt(stall, i);
        if (clicking)
        {
            if (slot && Hover(at)) stall.selected = stall.selected == slot->id && !own ? 0 : slot->id;
            continue;
        }
        if (slot && slot->id == stall.selected) Plate({at.iX - 8, at.iY - 6, at.iWidth + 16, at.iHeight + 25}, brass, chosen);
        if (!DrawArt(SlotArt, at.iX - 3, at.iY - 3)) Plate(at);
        if (!slot)
        {
            if (own) Label({at.iX, at.iY, at.iWidth, at.iHeight}, "+", Hover(at) ? gold : 0xFF6E7A80, true);
            continue;
        }
        const Rectangle2D inner(at.iX + 2, at.iY + 2, at.iWidth - 4, at.iHeight - 4);
        if (const DWORD plate = RarityPlate(slot->rarity)) Fill(inner, plate);
        if (Hover(at)) Fill(inner, 0x20FFFFFF);
        Dex::DrawItem({at.iX + 4, at.iY + 4, at.iWidth - 8, at.iHeight - 8}, slot->code);
        SpecIcon(slot->spec, at.iX + at.iWidth - 13, at.iY - 5, 20);
        if (IsPotion(slot->code))
        {
            const std::string count = Number(slot->count);
            const int width = Measure(CaptionFont(), count) + 8;
            const Rectangle2D badge(at.iX + at.iWidth - 3 - width, at.iY + at.iHeight - 20, width, 17);
            Fill(badge, 0xD0090D10);
            Text(badge, count, 0xFFFFFFFF, DT_CENTER);
        }
        const Rectangle2D below(at.iX - 10, at.iY + SlotTall + 1, at.iWidth + 20, 18);
        if (slot->display) Text(below, "Not for sale", faded, DT_CENTER);
        else if (!slot->price) Text(below, "Set a price", amber, DT_CENTER);
        else
        {
            const std::string text = Number(slot->price);
            const int width = Measure(CaptionFont(), text) + 17, x = below.iX + (below.iWidth - width) / 2;
            Coin(x, below.iY + 2, slot->currency);
            Text({x + 17, below.iY, width, 18}, text, slot->currency == Credits ? sky : gold);
        }
        if (Hover(at)) Tooltip(slot->id, at.iX, at.iY);
    }
}

void ItemName(const SlotRow& slot, int x, int y)
{
    if (clicking) return;
    Label({x, y, 210, 22}, Fit(TextFont(), slot.name, 206), RarityColor(slot.rarity));
    std::string note = slot.level ? Print("Lv. %d", int(slot.level)) : "";
    if (const auto* spec = SpecOf(slot.spec))
        note += (note.empty() ? "" : "  -  ") + std::string(GetCharacterClassStringByFlag(EClassFlag(FlagOf(*spec)))) + " spec";
    if (note.empty()) note = Each(slot.price, slot.count, slot.currency);
    Text({x, y + 21, 210, 18}, note, muted);
}

// --- My shop ------------------------------------------------------------------

void SalesPage(int x, int y)
{
    if (!salesReady)
    {
        if (!salesAsked || TICKCOUNT - salesAsked > 4000) { salesAsked = max(DWORD(1), DWORD(TICKCOUNT)); Ask(Sales); }
        Text({x + Left, y + 250, Wide, 24}, "Reading your sales...", muted, DT_CENTER);
        return;
    }
    if (std::any_of(sales.begin(), sales.end(), [](const SaleRow& sale) { return sale.paid != 0; }) &&
        Flat({x + Width - Left - 120, y + 57, 120, 28}, "Clear history")) { question = AskClear; return; }
    if (clicking) return;
    constexpr int Shown = 11;
    salesScroll = max(0, min(salesScroll, int(sales.size()) - Shown));
    Fill({x + Left, y + 96, Wide, 24}, 0xFF1D1813);
    Text({x + 64, y + 96, 200, 24}, "Item", muted);
    Text({x + 300, y + 96, 100, 24}, "Buyer", muted);
    Text({x + 400, y + 96, 100, 24}, "Price", muted, DT_RIGHT);
    Text({x + 500, y + 96, 90, 24}, "Market fee", muted, DT_RIGHT);
    Text({x + 590, y + 96, 110, 24}, "You receive", muted, DT_RIGHT);
    Text({x + 710, y + 96, 74, 24}, "Sold", muted, DT_RIGHT);
    int waiting = 0;
    for (const auto& sale : sales) if (!sale.paid) waiting += sale.price - sale.fee;
    if (sales.empty()) Text({x + Left, y + 250, Wide, 24}, "Nothing sold yet.", muted, DT_CENTER);
    for (int i = 0; i < Shown && salesScroll + i < int(sales.size()); ++i)
    {
        const auto& sale = sales[salesScroll + i];
        const Rectangle2D row(x + Left, y + 121 + i * 30, Wide - 12, 29);
        Fill(row, i % 2 ? 0xFF0E1417 : 0xFF12191D);
        Fill({row.iX, row.iY, 3, row.iHeight}, RarityColor(sale.rarity));
        Dex::DrawItem({row.iX + 8, row.iY + 1, 28, 27}, sale.code);
        Text({x + 64, row.iY, 230, 29}, Fit(CaptionFont(), sale.name, 226), RarityColor(sale.rarity));
        Text({x + 300, row.iY, 110, 29}, Fit(CaptionFont(), sale.buyer, 106));
        AmountRight(x + 498, row.iY + 5, sale.price, sale.currency);
        AmountRight(x + 588, row.iY + 5, sale.fee, sale.currency, muted);
        AmountRight(x + 698, row.iY + 5, sale.price - sale.fee, sale.currency, sale.paid ? 0 : amber);
        Text({x + 710, row.iY, 74, 29}, sale.paid ? Age(sale.minutes) : "waiting", sale.paid ? muted : amber, DT_RIGHT);
    }
    Scrollbar(x + Left + Wide - 8, y + 121, Shown * 30, salesScroll, Shown, int(sales.size()));
    if (waiting) Text({x + Left, y + 466, Wide, 20}, Print("%s are waiting for you. You receive them as soon as you can carry that much.", Money(waiting, Gold).c_str()), amber);
    else Text({x + Left, y + 466, Wide, 20}, "Credits are paid at once. Gold is paid while this character is in the game.", muted);
}

void StallPageView(int x, int y)
{
    if (PlateTab({x + Left, y + 56, 104, 30}, "My stall", !salesTab)) { salesTab = false; return; }
    if (PlateTab({x + Left + 108, y + 56, 104, 30}, "Sales", salesTab)) { salesTab = true; salesReady = false; salesAsked = 0; return; }
    if (Flat({x + Width - Left - 100, y + 464, 100, 28}, "To the Market")) { page = MarketPage; NewList(); return; }
    if (salesTab) return SalesPage(x, y);
    if (!mine.ready)
    {
        if (!mine.asked || TICKCOUNT - mine.asked > 4000) { mine.asked = max(DWORD(1), DWORD(TICKCOUNT)); Ask(Mine); }
        Text({x + Left, y + 250, Wide, 24}, "Opening your shop...", muted, DT_CENTER);
        return;
    }

    const int left = SecondsLeft(mine);
    const Rectangle2D name(x + 238, y + 56, 196, 30), market(x + 446, y + 56, 128, 30), start(x + Width - Left - 160, y + 56, 160, 30);
    Plate(name, Hover(name) ? brass : line, 0xFF070A0C);
    Text({name.iX + 10, name.iY, name.iWidth - 16, 30}, Fit(CaptionFont(), mine.card.title, 180));
    if (Press(name))
        return Prompt("Shop name", "The name buyers see above your shop.", mine.card.title, TitleSize - 1, [](const std::string& text) { ChangeSettings(text.c_str(), mine.card.market != 0); });
    if (Check(market, "On the Market", mine.card.market != 0)) return ChangeSettings(mine.card.title, !mine.card.market);
    const auto sums = Totals();
    if (left)
    {
        if (Metal(start, "Close shop", RedButton)) { Change(Close); return; }
    }
    else if (Metal(start, "Open shop", GreenButton, sums.count > 0)) { question = AskOpen; return; }

    if (!clicking)
    {
        Fill({x + Left, y + 98, 7, 7}, left ? mint : faded);
        Text({x + Left + 13, y + 92, 260, 18}, left ? Print("Open in %s  -  closes in %s", TownName(mine.card.map), TimeLeft(left).c_str()) :
            "Closed  -  buyers cannot see your shop", left ? mint : muted);
        // From right to left: what the seller gets, the fee and the list prices.
        int right = x + Width - Left;
        const auto group = [&](const char* title, const __int64 (&values)[2])
        {
            right = AmountRight(right, y + 92, values[1], Credits) - 8;
            right = AmountRight(right, y + 92, values[0], Gold) - 6;
            const int width = Measure(CaptionFont(), title);
            Text({right - width, y + 92, width + 4, 18}, title, muted);
            right -= width + 14;
        };
        const __int64 receive[2] = { sums.listed[0] - sums.fee[0], sums.listed[1] - sums.fee[1] };
        group("You receive", receive);
        if (mine.card.market) group("Fee 5%", sums.fee);
        if (right > x + 420) group("Listed", sums.listed);
    }

    SlotGrid(mine, true);

    const int bottom = y + 458;
    if (const auto* slot = Selected(mine))
    {
        ItemName(*slot, x + Left, bottom);
        const Rectangle2D price(x + 246, bottom + 6, 130, 28);
        Plate(price, Hover(price) ? brass : line, 0xFF070A0C);
        Text({price.iX, price.iY, price.iWidth - 10, 28}, slot->price ? Number(slot->price) : "Price...", slot->price ? pale : faded, DT_RIGHT);
        if (Press(price)) return AskPrice(*slot, slot->currency);
        // The number stays when the currency changes only if it makes sense, so the price is asked again.
        if (Flat({x + 384, bottom + 6, 58, 28}, "Gold", slot->currency == Gold) && slot->currency != Gold) return AskPrice(*slot, Gold);
        if (Flat({x + 442, bottom + 6, 62, 28}, "Credits", slot->currency == Credits) && slot->currency != Credits) return AskPrice(*slot, Credits);
        if (Check({x + 516, bottom + 6, 104, 28}, "Display only", slot->display != 0)) return ChangePrice(*slot, slot->price, slot->currency, !slot->display);
        if (Flat({x + 626, bottom + 6, 70, 28}, "Remove")) return TakeBack(*slot);
        Text({x + 246, bottom + 36, 440, 18}, slot->display ? "Buyers can look at it but not buy it." : !slot->price ? "Click the field to set a price." :
            mine.card.market ? Print("You receive %s after the fee of %s.", Money(slot->price - Fee(slot->price, slot->currency), slot->currency).c_str(),
                Money(Fee(slot->price, slot->currency), slot->currency).c_str()) : "Without the Market there is no fee.", muted);
    }
    else if (!clicking)
    {
        const bool empty = mine.slots.empty();
        Label({x + Left, bottom, 560, 22}, empty ? "Your shop is empty" : left ? "Your shop is open." : "Your shop is closed.", left ? mint : gold);
        Text({x + Left, bottom + 21, 660, 18}, empty ? "Right-click an item in your inventory to add it, or drop it on a free slot. Up to 30 items." : left ?
            "Select an item to change its price. If you close the game, your character stays here and keeps selling." :
            "Select an item to set its price. Your character stays here while the shop is open, also when you are offline.", muted);
    }

    if (!clicking && !question && Hover(market))
    {
        const Rectangle2D info(x + 372, y + 90, 380, 132);
        Plate(info, brass, 0xFA0A0E11);
        Label({info.iX + 12, info.iY + 6, 340, 22}, "On the Market", gold);
        const char* lines[] = { "Buyers in both towns find your items in the Market.", "The Market fee is 5% of each sale.",
            "Credits round up, at least 1 Credit. Prices start at 10 Credits.", "Untick it for no fee: buyers then only find your shop in town." };
        for (int i = 0; i < 4; ++i) Text({info.iX + 12, info.iY + 32 + i * 23, 360, 20}, lines[i], i == 3 ? muted : pale);
    }
}

// --- The shop of another player -----------------------------------------------

void VisitPageView(int x, int y)
{
    if (!other.ready)
    {
        if (TICKCOUNT - other.asked > 8000) { Hide(); return; }
        Text({x + Left, y + 250, Wide, 24}, "Opening the shop...", muted, DT_CENTER);
        return;
    }
    const auto& card = other.card;
    if (!clicking)
    {
        Label({x + Left, y + 58, 330, 24}, Fit(TextFont(), card.title, 320), gold);
        Fill({x + Left, y + 98, 7, 7}, card.online ? mint : faded);
        Text({x + Left + 13, y + 92, 400, 18}, Print("%s  -  %s  -  %s", card.seller, card.online ? "Online" : "Offline", TownName(card.map)), muted);
        int right = AmountRight(x + Width - Left, y + 92, ACCOUNTHANDLER->GetCoinAmount(), Credits) - 8;
        right = AmountRight(right, y + 92, UNITDATA->sCharacterData.iGold, Gold) - 6;
        Text({right - 80, y + 92, 76, 18}, "You have", muted, DT_RIGHT);
    }
    if (Flat({x + Width - Left - 212, y + 57, 100, 28}, "Whisper", false, card.online != 0)) { SocialWindow::WhisperTo(card.seller); Hide(); return; }
    if (Flat({x + Width - Left - 104, y + 57, 104, 28}, "To the Market")) { page = MarketPage; NewList(); return; }
    SlotGrid(other, false);
    const int bottom = y + 458;
    const auto* slot = Selected(other);
    if (!slot)
    {
        if (!clicking) Label({x + Left, bottom + 10, 600, 24}, other.slots.empty() ? "Everything is sold." : "Select an item to buy it.", muted);
        return;
    }
    ItemName(*slot, x + Left, bottom);
    if (slot->display) return Text({x + Width - Left - 200, bottom + 6, 200, 28}, "Not for sale", faded, DT_RIGHT);
    const int balance = slot->currency == Credits ? ACCOUNTHANDLER->GetCoinAmount() : UNITDATA->sCharacterData.iGold;
    const bool enough = balance >= slot->price;
    if (!clicking)
    {
        const Rectangle2D price(x + 400, bottom + 8, 220, 24);
        Label(price, (Money(slot->price, slot->currency) + (enough ? "" : "  (not enough)")).c_str(), !enough ? coral : slot->currency == Credits ? sky : gold, true);
    }
    if (Metal({x + Width - Left - 150, bottom + 4, 150, 32}, "Buy", GreenButton, enough)) question = AskBuy;
}

// --- Questions ----------------------------------------------------------------

void ClearView(int x, int y)
{
    const Rectangle2D r(x + (Width - 430) / 2, y + 150, 430, 172);
    if (!clicking)
    {
        Fill({x + 4, y + 47, Width - 8, Height - 52}, 0xA0000000);
        Plate(r, brass, 0xFF0F1417);
        Plate({r.iX + 3, r.iY + 3, r.iWidth - 6, r.iHeight - 6}, 0xFF54432E, 0xFF0F1417);
        Serif({r.iX, r.iY + 12, r.iWidth, 32}, "CLEAR THE HISTORY?", gold, 24, DT_CENTER);
        Fill({r.iX + 16, r.iY + 48, r.iWidth - 32, 1}, brass);
        Text({r.iX, r.iY + 60, r.iWidth, 18}, "All your finished sales leave this list for good.", pale, DT_CENTER);
        Text({r.iX, r.iY + 80, r.iWidth, 18}, "Gold that is still waiting for you stays in it.", muted, DT_CENTER);
    }
    const int buttons = r.iY + r.iHeight - 46;
    if (Metal({r.iX + 68, buttons, 140, 32}, "Clear", RedButton))
    {
        question = NoQuestion;
        salesReady = false;
        salesScroll = 0;
        salesAsked = max(DWORD(1), DWORD(TICKCOUNT));
        Ask(ClearSales);
        return;
    }
    if (Metal({r.iX + r.iWidth - 208, buttons, 140, 32}, "Back", BrownButton)) question = NoQuestion;
}

void QuestionView(int x, int y)
{
    if (question == AskClear) return ClearView(x, y);
    const Rectangle2D r(x + (Width - 430) / 2, y + 116, 430, question == AskOpen ? 300 : 236);
    if (!clicking)
    {
        Fill({x + 4, y + 47, Width - 8, Height - 52}, 0xA0000000);
        Plate(r, brass, 0xFF0F1417);
        Plate({r.iX + 3, r.iY + 3, r.iWidth - 6, r.iHeight - 6}, 0xFF54432E, 0xFF0F1417);
        Serif({r.iX, r.iY + 12, r.iWidth, 32}, question == AskOpen ? "OPEN YOUR SHOP?" : "BUY THIS ITEM?", gold, 24, DT_CENTER);
        Fill({r.iX + 16, r.iY + 48, r.iWidth - 32, 1}, brass);
    }
    const auto* slot = Selected(other);
    if (question == AskBuy && !slot) { question = NoQuestion; return; }
    const int buttons = r.iY + r.iHeight - 46;
    if (question == AskOpen)
    {
        const auto sums = Totals();
        if (!clicking)
        {
            Text({r.iX, r.iY + 56, r.iWidth, 20}, Print("%d item%s for sale  -  %s  -  closes in %d h", sums.count, sums.count == 1 ? "" : "s",
                mine.card.market ? "on the Market" : "not on the Market", int(OpenHours)), muted, DT_CENTER);
            const Rectangle2D table(r.iX + 36, r.iY + 82, r.iWidth - 72, 118);
            Plate(table, line, 0xFF090D10);
            Fill({table.iX + 1, table.iY + 1, table.iWidth - 2, 24}, 0xFF1D1813);
            const int first = table.iX + 236, second = table.iX + table.iWidth - 14;
            Text({first - 100, table.iY, 100, 25}, "Gold", muted, DT_RIGHT);
            Text({second - 100, table.iY, 100, 25}, "Credits", muted, DT_RIGHT);
            const char* names[] = { "Listed", mine.card.market ? "Market fee 5%" : "No Market fee", "You receive" };
            for (int i = 0; i < 3; ++i)
            {
                const int top = table.iY + 31 + i * 28 + (i == 2 ? 4 : 0);
                Text({table.iX + 14, top, 130, 18}, names[i], i == 2 ? gold : pale);
                for (int c = 0; c < 2; ++c)
                {
                    const __int64 value = i == 0 ? sums.listed[c] : i == 1 ? -sums.fee[c] : sums.listed[c] - sums.fee[c];
                    AmountRight(c ? second : first, top, value, c, i == 1 ? muted : 0);
                }
            }
            Fill({table.iX + 14, table.iY + 86, table.iWidth - 28, 1}, line);
            Text({r.iX, r.iY + 204, r.iWidth, 18}, mine.card.market ? "The fee comes off each sale. Credits round up, at least 1 Credit." : "Buyers only find your shop here in town.", muted, DT_CENTER);
            Text({r.iX, r.iY + 222, r.iWidth, 18}, "You cannot walk while it is open. It stays open when you log out.", muted, DT_CENTER);
        }
        if (Metal({r.iX + 68, buttons, 140, 32}, "Open shop", GreenButton)) { question = NoQuestion; SendOpen(); return; }
    }
    else
    {
        if (!clicking)
        {
            const Rectangle2D picture(r.iX + 36, r.iY + 62, 64, 78);
            Plate(picture, brass, RarityPlate(slot->rarity) ? RarityPlate(slot->rarity) : 0xFF090D10);
            Dex::DrawItem({picture.iX + 4, picture.iY + 4, picture.iWidth - 8, picture.iHeight - 8}, slot->code);
            const int text = r.iX + 116;
            Label({text, r.iY + 62, 290, 24}, Fit(TextFont(), slot->name, 286), RarityColor(slot->rarity));
            Text({text, r.iY + 86, 290, 18}, Print("Seller: %s", other.card.seller), muted);
            Label({text, r.iY + 108, 290, 24}, Money(slot->price, slot->currency).c_str(), slot->currency == Credits ? sky : gold);
            Text({text, r.iY + 131, 290, 18}, Each(slot->price, slot->count, slot->currency), muted);
            const int balance = slot->currency == Credits ? ACCOUNTHANDLER->GetCoinAmount() : UNITDATA->sCharacterData.iGold;
            Text({r.iX, r.iY + 154, r.iWidth, 18}, Print("You have %s left after this.", Money(max(0, balance - slot->price), slot->currency).c_str()), muted, DT_CENTER);
        }
        if (Metal({r.iX + 68, buttons, 140, 32}, "Buy", GreenButton))
        {
            question = NoQuestion;
            if (const char* problem = NoRoom(slot->id, slot->code, slot->count)) { Say(problem, true); return; }
            Request request;
            request.action = Buy;
            request.id = slot->id;
            request.price = slot->price;
            request.currency = slot->currency;
            Change(request);
            return;
        }
    }
    if (Metal({r.iX + r.iWidth - 208, buttons, 140, 32}, "Back", BrownButton)) question = NoQuestion;
}

// --- The Market ---------------------------------------------------------------

constexpr int ListLeft = 166, ListTop = 166, RowTall = 30, RowsShown = 9;
const char* const categoryNames[Categories] = { "All items", "Weapons", "Armor", "Accessories", "Materials", "Potions", "Premiums", "Cosmetics", "Others" };

Place PlaceOf(const Row& row)
{
    Place result;
    result.shop = row.shop;
    result.map = row.map;
    result.x = row.x;
    result.z = row.z;
    result.id = row.id;
    result.price = row.price;
    result.level = row.level;
    result.count = row.count;
    result.code = row.code;
    result.currency = row.currency;
    result.rarity = row.rarity;
    result.online = row.online;
    result.seller = row.seller;
    result.item = row.name;
    return result;
}

Place PlaceOf(const ShopRow& row)
{
    Place result;
    result.shop = row.shop;
    result.map = row.map;
    result.x = row.x;
    result.z = row.z;
    result.online = row.online;
    result.seller = row.seller;
    result.title = row.title;
    return result;
}

void SetWaypoint(const Place& to)
{
    QuestNavigator::SetWaypoint(to.map, float(to.x), float(to.z), Print("Shop of %s", to.seller.c_str()).c_str());
    Say(Print("Follow the arrow to the shop of %s.", to.seller.c_str()), false);
    Hide();
}

// The footer of the list and the side of the map: visit a shop that is close, or lead the way.
bool WayButton(Rectangle2D r, const Place& to, ArtId art)
{
    const bool close = DistanceTo(to.map, to.x, to.z) < Reach;
    if (!Metal(r, close ? "Visit shop" : "Set waypoint", art)) return false;
    if (close) VisitShop(to.shop);
    else SetWaypoint(to);
    return true;
}

void Header(int x, int y, int wide, const char* text, int sort, int align = DT_LEFT)
{
    const Rectangle2D box(x, y, wide, 24);
    if (!clicking)
    {
        const bool active = sort >= 0 && filter.sort == sort;
        Caption(box, active ? Print("%s %s", text, (sort == ByName || sort == ByPrice) != (filter.reversed != 0) ? "^" : "v").c_str() : text,
            active ? gold : sort >= 0 && Hover(box) ? pale : muted, align);
    }
    else if (sort >= 0 && Hover(box))
    {
        filter.reversed = filter.sort == sort ? !filter.reversed : sort == ByLevel;
        filter.sort = char(sort);
        NewList();
    }
}

template <class T, class Draw> void Rows(int x, int y, std::vector<T>& rows, int T::* key, Draw draw)
{
    auto& list = lists[tab];
    if (list.total < 0)
    {
        if (TICKCOUNT - list.asked > 4000) AskList(0);
        Text({x + ListLeft, y + 280, 630, 24}, "Reading the Market...", muted, DT_CENTER);
        return;
    }
    if (!list.total) Text({x + ListLeft, y + 280, 630, 24}, tab ? "No shop is on the Market right now." : "Nothing matches your search.", muted, DT_CENTER);
    list.scroll = max(0, min(list.scroll, list.total - RowsShown));
    for (int i = 0; i < RowsShown && list.scroll + i < list.total; ++i)
    {
        const Rectangle2D row(x + ListLeft, y + ListTop + i * RowTall, 624, RowTall - 1);
        const int index = list.scroll + i;
        if (index >= int(rows.size()) || !(rows[index].*key))
        {
            // Not read yet. The answer brings the rows around it as well.
            if (!clicking && (list.askedFirst != index || TICKCOUNT - list.asked > 3000) && TICKCOUNT - list.asked > 250) AskList(index);
            continue;
        }
        const int id = rows[index].*key;
        if (clicking)
        {
            if (Hover(row)) list.selected = id;
            continue;
        }
        const bool active = id == list.selected;
        if (active) Plate(row, brass, chosen);
        else Fill(row, Hover(row) ? 0xFF1B2429 : i % 2 ? 0xFF0E1417 : 0xFF12191D);
        draw(rows[index], row);
    }
    Scrollbar(x + ListLeft + 626, y + ListTop, RowsShown * RowTall - 1, list.scroll, RowsShown, list.total);
}

void Seller(int x, int y, const char* name, bool online)
{
    Fill({x, y + 11, 6, 6}, online ? mint : 0xFF56626A);
    Text({x + 11, y, 96, RowTall - 1}, Fit(CaptionFont(), name, 92));
}

void AskNumber(const char* title, int current, short* level, int* amount)
{
    Prompt(title, "Leave it empty for no limit.", current ? std::to_string(current) : "", 13, [level, amount](const std::string& text)
    {
        const int value = text.empty() ? 0 : max(0, Amount(text));
        if (level) *level = short(min(value, 999));
        else *amount = value;
    });
}

void MenuView(int x, int y)
{
    if (menu == CurrencyMenu || menu == TownMenu)
    {
        const bool town = menu == TownMenu;
        const char* currencies[] = { "Gold", "Credits", "All" };
        const Rectangle2D box(town ? x + 682 : x + 594, y + 123, town ? 120 : 82, 3 * 28 + 6);
        Plate(box, brass, 0xFC0A0E11);
        for (int i = 0; i < 3; ++i)
        {
            const Rectangle2D entry(box.iX + 3, box.iY + 3 + i * 28, box.iWidth - 6, 28);
            const int map = i == 1 ? MAPID_RicartenTown : i == 2 ? MAPID_PillaiTown : 0, currency = (i + 2) % 3;
            const bool active = town ? filter.map == map : filter.currency == currency;
            if (!clicking)
            {
                if (active || Hover(entry)) Fill(entry, active ? chosen : 0xFF1B2226);
                Text(entry, town ? map ? TownName(map) : "All" : currencies[currency], active ? gold : pale, DT_CENTER);
            }
            else if (Hover(entry))
            {
                if (town) filter.map = map;
                else filter.currency = char(currency);
                if (filter.currency == AnyCurrency) filter.minPrice = filter.maxPrice = 0;
                menu = NoMenu;
                NewList();
                return;
            }
        }
        if (clicking && !Hover(box)) menu = NoMenu;
        return;
    }

    const Rectangle2D box(x + 390, y + 123, 344, 318);
    if (clicking && !Hover(box)) { menu = NoMenu; return; }
    Plate(box, brass, 0xFC0A0E11);
    const int left = box.iX + 12;
    int top = box.iY + 6;
    Text({left, top, 100, 20}, "SPEC", amber);
    top += 22;
    for (int i = 0; i < 12; ++i)
    {
        const Rectangle2D chip(left + i % 5 * 64, top + i / 5 * 29, 61, 26);
        const int value = i == 0 ? -1 : i == 11 ? 0 : FlagOf(specs[i - 1]);
        const char* name = i == 0 ? "All" : i == 11 ? "No spec" : specs[i - 1].name;
        if (!clicking)
        {
            Plate(chip, filter.spec == value || Hover(chip) ? brass : line, filter.spec == value ? chosen : dark);
            const bool icon = i > 0 && i < 11;
            if (icon) Portrait(specs[i - 1].job, chip.iX + 4, chip.iY + 4, 19.0f);
            Text({chip.iX + (icon ? 25 : 0), chip.iY, chip.iWidth - (icon ? 25 : 0), 26}, name, pale, icon ? DT_LEFT : DT_CENTER);
        }
        else if (Hover(chip)) { filter.spec = value; return; }
    }
    top += 3 * 29 + 4;
    Text({left, top, 100, 20}, "RARITY", amber);
    top += 22;
    static const char* const rarities[] = { "Any", "Common", "Uncommon", "Rare", "Epic", "Legendary" };
    static const int widths[] = { 36, 60, 72, 40, 38, 68 };
    for (int i = 0, at = left; i < 6; at += widths[i++] + 1)
        if (Flat({at, top, widths[i], 26}, rarities[i], filter.rarity == i, true, i ? RarityColor(i) : pale)) { filter.rarity = char(i); return; }
    top += 34;
    Text({left, top, 100, 20}, "LEVEL", amber);
    Text({left + 132, top, 100, 20}, "PRICE", amber);
    top += 22;
    const bool priced = filter.currency != AnyCurrency;
    const auto field = [&](int at, int wide, int value, const char* empty, bool enabled)
    { return Flat({left + at, top, wide, 27}, value ? Fit(CaptionFont(), Number(value), wide - 6) : empty, false, enabled, value ? pale : faded); };
    if (field(0, 48, filter.minLevel, "Min", true)) return AskNumber("Lowest level", filter.minLevel, &filter.minLevel, nullptr);
    Text({left + 48, top, 22, 27}, "to", muted, DT_CENTER);
    if (field(70, 48, filter.maxLevel, "Max", true)) return AskNumber("Highest level", filter.maxLevel, &filter.maxLevel, nullptr);
    if (field(132, 82, filter.minPrice, "From", priced)) return AskNumber("Lowest price", filter.minPrice, nullptr, &filter.minPrice);
    Text({left + 214, top, 22, 27}, "to", muted, DT_CENTER);
    if (field(236, 82, filter.maxPrice, "To", priced)) return AskNumber("Highest price", filter.maxPrice, nullptr, &filter.maxPrice);
    top += 32;
    if (!priced) Text({left, top, 320, 18}, "A price range needs one currency: pick Gold or Credits.", muted);
    if (Flat({left, box.iY + box.iHeight - 38, 90, 28}, "Reset"))
    {
        filter.spec = -1;
        filter.rarity = 0;
        filter.minLevel = filter.maxLevel = 0;
        filter.minPrice = filter.maxPrice = 0;
        menu = NoMenu;
        NewList();
    }
    else if (Metal({box.iX + box.iWidth - 112, box.iY + box.iHeight - 40, 100, 30}, "Apply", BrownButton)) { menu = NoMenu; NewList(); }
}

void MarketPageView(int x, int y)
{
    for (int i = 0; i < 2; ++i)
        if (PlateTab({x + Left + i * 100, y + 56, 96, 30}, i ? "Players" : "Items", tab == i))
        {
            tab = i;
            NewList();
            return;
        }
    if (Metal({x + Width - Left - 120, y + 56, 120, 30}, "My shop", GreenButton)) { ShowStall(); return; }
    Text({x + 420, y + 56, 252, 30}, "Find an item. Visit the shop to buy it.", muted, DT_RIGHT);

    // Categories.
    Text({x + Left, y + 94, 100, 26}, "BROWSE", amber);
    const Rectangle2D side(x + Left, y + 124, 140, 311);
    Plate(side, line, 0xFF0B0F12);
    for (int i = 0; i < Categories; ++i)
    {
        const Rectangle2D entry(side.iX + 4, side.iY + 4 + i * 28, side.iWidth - 8, 27);
        const bool active = !tab && filter.category == i;
        if (!clicking)
        {
            if (active) Plate(entry, brass, chosen);
            else if (Hover(entry)) Fill(entry, 0xFF1B2226);
            Text({entry.iX + 10, entry.iY, 110, 27}, categoryNames[i], active ? gold : pale);
        }
        else if (Hover(entry)) { tab = 0; filter.category = char(i); NewList(); return; }
    }
    Text({side.iX + 10, side.iY + 264, 126, 18}, "Hover an item", faded);
    Text({side.iX + 10, side.iY + 282, 126, 18}, "to see its stats.", faded);

    // Search and filters.
    auto& search = tab ? playerSearch : filter.text;
    const Rectangle2D input(x + ListLeft, y + 94, tab ? 420 : 236, 28), clear(input.iX + input.iWidth - 26, input.iY, 26, 28);
    Plate(input, Hover(input) ? brass : line, 0xFF070A0C);
    Text({input.iX + 10, input.iY, input.iWidth - 40, 28}, search[0] ? Fit(CaptionFont(), search, input.iWidth - 44) : tab ? "Player or shop name..." : "Item name...", search[0] ? pale : faded);
    if (search[0])
    {
        Text(clear, "x", Hover(clear) ? 0xFFFFFFFF : muted, DT_CENTER);
        if (Press(clear)) { search[0] = 0; NewList(); return; }
    }
    if (Press(input))
    {
        static bool players;
        players = tab != 0;
        return Prompt("Market", players ? "Name of a player or shop. Leave it empty for all." : "Item to look for, in any word order. Leave it empty for all.", search, TitleSize - 1,
            [](const std::string& text) { strncpy_s(players ? playerSearch : filter.text, text.c_str(), _TRUNCATE); NewList(); });
    }
    if (Metal({input.iX + input.iWidth + 6, y + 93, 88, 30}, "Search", BrownButton)) { NewList(); return; }
    if (!tab)
    {
        const bool filtered = filter.spec >= 0 || filter.rarity || filter.minLevel || filter.maxLevel || filter.minPrice || filter.maxPrice;
        if (Flat({x + 500, y + 94, 88, 28}, "Filters  v", menu == FilterMenu || filtered, true, filtered ? gold : pale)) { menu = FilterMenu; return; }
        if (Flat({x + 594, y + 94, 82, 28}, filter.currency == Gold ? "Gold  v" : filter.currency == Credits ? "Credits  v" : "All  v", menu == CurrencyMenu)) { menu = CurrencyMenu; return; }
    }
    if (Flat({x + 682, y + 94, 120, 28}, Print("Town: %s  v", filter.map ? TownName(filter.map) : "All").c_str(), menu == TownMenu)) { menu = TownMenu; return; }

    auto& list = lists[tab];
    Fill({x + ListLeft, y + 142, 634, 23}, clicking ? 0 : 0xFF1D1813);
    if (tab)
    {
        Text({x + ListLeft, y + 124, 300, 18}, list.total >= 0 ? Print("%s shop%s", Number(list.total).c_str(), list.total == 1 ? "" : "s") : "", muted);
        Header(x + 178, y + 142, 120, "Player", -1);
        Header(x + 306, y + 142, 200, "Shop", -1);
        Header(x + 560, y + 142, 60, "Items", -1, DT_RIGHT);
        Header(x + 640, y + 142, 70, "Town", -1);
        Header(x + 710, y + 142, 74, "Opened", -1, DT_RIGHT);
        Rows(x, y, list.shops, &ShopRow::shop, [&](const ShopRow& row, Rectangle2D box)
        {
            Seller(x + 178, box.iY, row.seller, row.online != 0);
            Text({x + 306, box.iY, 260, 29}, Fit(CaptionFont(), row.title, 256), gold);
            Text({x + 560, box.iY, 60, 29}, Print("%d", int(row.items)), pale, DT_RIGHT);
            Text({x + 640, box.iY, 70, 29}, TownName(row.map));
            Text({x + 710, box.iY, 74, 29}, Age(row.minutes), muted, DT_RIGHT);
        });
    }
    else
    {
        static const char* const orders[4][2] = { { "Newest first", "Oldest first" }, { "Names from A to Z", "Names from Z to A" },
            { "Lowest level first", "Highest level first" }, { "Lowest price first", "Highest price first" } };
        Text({x + ListLeft, y + 124, 300, 18}, list.total >= 0 ? Print("%s listing%s  -  %s", Number(list.total).c_str(), list.total == 1 ? "" : "s", categoryNames[int(filter.category)]) : "", muted);
        Text({x + 600, y + 124, 200, 18}, orders[int(filter.sort)][filter.reversed != 0], muted, DT_RIGHT);
        const int number = list.number;
        Header(x + 210, y + 142, 100, "Item", ByName);
        if (list.number == number) Header(x + 392, y + 142, 40, "Spec", -1);
        if (list.number == number) Header(x + 446, y + 142, 40, "Lv.", ByLevel);
        if (list.number == number) Header(x + 500, y + 142, 74, "Price", ByPrice, DT_RIGHT);
        if (list.number == number) Header(x + 604, y + 142, 80, "Seller", -1);
        if (list.number == number) Header(x + 694, y + 142, 50, "Town", -1);
        if (list.number == number) Header(x + 730, y + 142, 56, "Listed", Newest, DT_RIGHT);
        if (list.number != number) return;
        Rows(x, y, list.items, &Row::id, [&](const Row& row, Rectangle2D box)
        {
            Fill({box.iX, box.iY, 3, box.iHeight}, RarityColor(row.rarity));
            Dex::DrawItem({box.iX + 8, box.iY + 1, 30, 27}, row.code);
            Text({x + 210, box.iY, 180, 29}, Fit(CaptionFont(), row.name, 176), RarityColor(row.rarity));
            if (const auto* spec = SpecOf(row.spec))
            {
                Portrait(spec->job, x + 388, box.iY + 6, 19.0f);
                Text({x + 410, box.iY, 36, 29}, spec->name);
            }
            else Text({x + 398, box.iY, 30, 29}, "-", faded);
            Text({x + 446, box.iY, 40, 29}, row.level ? Print("%d", int(row.level)) : "-", row.level ? pale : faded);
            const std::string price = Number(row.price);
            Text({x + 480, box.iY, 94, 29}, price, row.currency == Credits ? sky : gold, DT_RIGHT);
            Coin(x + 579, box.iY + 7, row.currency);
            Seller(x + 604, box.iY, row.seller, row.online != 0);
            Text({x + 694, box.iY, 60, 29}, TownName(row.map));
            Text({x + 744, box.iY, 42, 29}, Age(row.minutes), muted, DT_RIGHT);
            if (Hover(box)) Tooltip(row.id, box.iX + 10, box.iY);
        });
    }

    // The selected row.
    if (!clicking) Fill({x + Left, y + 442, Wide, 1}, brass);
    Place selected;
    if (tab) { for (const auto& row : list.shops) if (row.shop && row.shop == list.selected) selected = PlaceOf(row); }
    else for (const auto& row : list.items) if (row.id && row.id == list.selected) selected = PlaceOf(row);
    if (!selected.shop)
    {
        Text({x + Left, y + 458, 600, 28}, tab ? "Select a shop to find it in town." : "Select an item to find its shop in town.", muted);
        return;
    }
    if (!clicking)
    {
        Label({x + Left, y + 452, 400, 22}, Fit(TextFont(), tab ? selected.title : selected.item, 380), tab ? gold : RarityColor(selected.rarity));
        const std::string each = tab ? "" : Each(selected.price, selected.count, selected.currency);
        Text({x + Left, y + 474, 416, 18}, Print("%s  -  %s  -  %s Town%s%s", selected.seller.c_str(), selected.online ? "Online" : "Offline", TownName(selected.map),
            tab ? "" : "  -  ", tab ? "" : each.empty() ? Money(selected.price, selected.currency).c_str() : each.c_str()), muted);
    }
    if (Metal({x + 440, y + 456, 128, 32}, "Show on map", GreenButton)) { place = selected; page = MapPage; return; }
    if (WayButton({x + 574, y + 456, 128, 32}, selected, BrownButton)) return;
    if (Flat({x + 712, y + 458, 90, 28}, "Whisper", false, selected.online != 0)) { SocialWindow::WhisperTo(selected.seller.c_str()); Hide(); }
}

// --- The map ------------------------------------------------------------------

// The mini map of a town, the part of it that is not empty and the area of the world it covers.
struct TownMap
{
    int map;
    const char* file;
    int size, x, y, w, h;
    float west, south, east, north;
    IDirect3DTexture9* texture;
    bool tried;
};
TownMap towns[] = {
    { MAPID_RicartenTown, "Field\\map\\village-2.tga", 256, 46, 36, 196, 182, -3498.27f, -22373.26f, 5584.69f, -13194.36f },
    { MAPID_PillaiTown, "Field\\map\\pilai.tga", 512, 110, 28, 328, 338, -1878.32f, 69251.22f, 5981.09f, 79459.05f } };

void MapPageView(int x, int y)
{
    TownMap* town = nullptr;
    for (auto& entry : towns) if (entry.map == place.map) town = &entry;
    if (!town) { page = MarketPage; return; }
    if (!town->tried)
    {
        town->tried = true;
        if (FAILED(D3DXCreateTextureFromFileExA(GRAPHICENGINE->GetDevice(), town->file, town->size, town->size, 1, 0, D3DFMT_A8R8G8B8,
            D3DPOOL_MANAGED, D3DX_FILTER_TRIANGLE, D3DX_FILTER_NONE, 0, nullptr, nullptr, &town->texture))) town->texture = nullptr;
    }
    const Rectangle2D area(x + Left, y + 56, 540, 448);
    if (!clicking)
    {
        Plate(area, line, 0xFF0D1519);
        const float scale = min(float(area.iWidth - 12) / town->w, float(area.iHeight - 12) / town->h);
        const float left = area.iX + (area.iWidth - town->w * scale) / 2, top = area.iY + (area.iHeight - town->h * scale) / 2;
        const auto at = [&](float worldX, float worldZ, int& screenX, int& screenY)
        {
            screenX = int(left + ((worldX - town->west) / (town->east - town->west) * town->size - town->x) * scale);
            screenY = int(top + ((town->north - worldZ) / (town->north - town->south) * town->size - town->y) * scale);
        };
        if (town->texture) UI::ImageRender::Render(town->texture, int(left), int(top), town->w, town->h, town->x, town->y, 0xFFFFFFFF, scale);
        int px, py;
        if (MAP_ID == town->map && UNITDATA)
        {
            at(UNITDATA->sPosition.iX / 256.0f, UNITDATA->sPosition.iZ / 256.0f, px, py);
            Rounded({px - 6, py - 6, 12, 12}, 0xFF0A0604);
            Rounded({px - 4, py - 4, 8, 8}, mint);
            Text({px - 40, py + 6, 80, 16}, "You", mint, DT_CENTER);
        }
        at(float(place.x), float(place.z), px, py);
        DrawArt(PinArt, px - 15, py - 35);
    }
    const int side = x + 572, wide = 230;
    Plate({side, y + 56, wide, 448}, line, 0xFF0B0F12);
    if (!clicking)
    {
        Serif({side + 14, y + 66, wide - 20, 30}, Print("%s Town", TownName(place.map)).c_str(), gold, 24);
        int top = y + 108;
        if (!place.item.empty())
        {
            Dex::DrawItem({side + 14, top, 44, 44}, place.code);
            Label({side + 66, top, 156, 24}, Fit(TextFont(), place.item, 154), RarityColor(place.rarity));
            Text({side + 66, top + 22, 156, 18}, place.level ? Print("Level %d", place.level) : Each(place.price, place.count, place.currency), muted);
            Label({side + 14, top + 56, wide - 28, 24}, Money(place.price, place.currency).c_str(), place.currency == Credits ? sky : gold);
            top += 94;
        }
        Label({side + 14, top, wide - 28, 22}, Fit(TextFont(), place.seller, wide - 28), pale);
        Text({side + 14, top + 22, wide - 28, 18}, place.online ? "Online" : "Offline  -  the shop is still open", place.online ? mint : muted);
        if (!place.title.empty()) Text({side + 14, top + 42, wide - 28, 18}, Fit(CaptionFont(), place.title, wide - 28), muted);
        Text({side + 14, y + 326, wide - 28, 18}, "Follow an arrow to the shop.", amber);
        Text({side + 14, y + 344, wide - 28, 18}, "You buy there in person.", amber);
    }
    if (WayButton({side + 14, y + 372, wide - 28, 34}, place, GreenButton)) return;
    if (Metal({side + 14, y + 412, wide - 28, 34}, "Back to Market", BrownButton)) { page = MarketPage; return; }
    if (Flat({side + 14, y + 456, wide - 28, 30}, "Whisper seller", false, place.online != 0)) { SocialWindow::WhisperTo(place.seller.c_str()); Hide(); }
}

void Panel()
{
    const auto box = Box();
    if (!clicking)
    {
        const std::string seller = other.ready ? Print("%s'S SHOP", other.card.seller) : "SHOP";
        std::string title = page == StallPage ? "PERSONAL SHOP" : page == VisitPage ? seller : page == MapPage ? "TOWN MAP" : "MARKET";
        std::transform(title.begin(), title.end(), title.begin(), [](char c) { return char(toupper((unsigned char)c)); });
        // Long names do not fit on the plaque.
        Frame(box, title.size() > 18 ? "SHOP" : title.c_str(), MarketArt);
        DrawClose(box);
    }
    else if (Hover(CloseButton(box))) { Hide(); return; }
    else if (Hover({box.iX, box.iY, box.iWidth, 48}))
    {
        dragging = true;
        dragX = MOUSEHANDLER->GetPosition()->iX - box.iX;
        dragY = MOUSEHANDLER->GetPosition()->iY - box.iY;
        return;
    }
    // Only the topmost layer gets the click.
    if (clicking && question) return QuestionView(box.iX, box.iY);
    if (clicking && menu) return MenuView(box.iX, box.iY);
    if (page == MarketPage) MarketPageView(box.iX, box.iY);
    else if (page == MapPage) MapPageView(box.iX, box.iY);
    else if (page == StallPage) StallPageView(box.iX, box.iY);
    else VisitPageView(box.iX, box.iY);
    if (clicking || !open) return;
    if (menu) MenuView(box.iX, box.iY);
    if (question) QuestionView(box.iX, box.iY);
}

void Show(Page target)
{
    AutoPlay::ClosePanels();
    SocialWindow::Close();
    QUESTBOOKHANDLER->Close();
    if (COINHANDLER->GetWindow()->IsOpen()) COINHANDLER->GetWindow()->Close();
    page = target;
    menu = NoMenu;
    question = NoQuestion;
    open = true;
}

// The own shop, if it is open in this town and has something to sell.
const ShopRow* OwnSign()
{
    if (signsMap != MAP_ID || !InTown()) return nullptr;
    for (const auto& shop : signs) if (!_stricmp(shop.seller, UNITDATA->sCharacterData.szName)) return &shop;
    return nullptr;
}

// The shops around the character change slowly. Every answer brings one part of the list.
void UpdateSigns()
{
    if (!InTown())
    {
        signs.clear();
        drawnSigns.clear();
        ShopFigure::Clear();
        signsMap = -1;
        return;
    }
    if (signsMap != MAP_ID)
    {
        signs.clear();
        ShopFigure::Clear();
        signsMap = MAP_ID;
        signsAsked = 0;
    }
    if (signsAsked && TICKCOUNT - signsAsked < 10000) return;
    signsAsked = max(DWORD(1), DWORD(TICKCOUNT));
    signsArriving.clear();
    Ask(Signs);
}
}

bool IsOpen() { return open; }

bool Holding() { return OwnSign() != nullptr; }

// Like the old personal shop: the character cannot leave while the shop is open. After a login the character
// goes back to it, because the shop stays open while the owner is offline.
void Hold()
{
    if (!InTown()) { homeMap = -1; homeAsked = 0; return; }
    if (homeMap != MAP_ID && (!homeAsked || TICKCOUNT - homeAsked > 3000))
    {
        homeAsked = max(DWORD(1), DWORD(TICKCOUNT));
        Ask(Mine);
    }
    const auto* shop = OwnSign();
    if (!shop) return;
    UNITDATA->bWalking = FALSE;
    if (DistanceTo(signsMap, shop->x, shop->z) > 4) ShopFigure::Stand(signsMap, shop->x, shop->y, shop->z, shop->look.angle);
}

bool InTown()
{
    return Game::GetGameMode() == GAMEMODE_InGame && UNITDATA && UNITDATA->iID && Town(MAP_ID);
}

void Toggle()
{
    if (open) { Hide(); return; }
    if (!InTown()) { TITLEBOX("The Market is only open in Ricarten and Pillai"); return; }
    Show(MarketPage);
    NewList();
}

void ShowStall()
{
    if (!InTown()) { TITLEBOX("You can only work on your shop in Ricarten and Pillai"); return; }
    if (WINDOW_ISOPEN_WAREHOUSE || WINDOW_ISOPEN_TRADE || WINDOW_ISOPEN_NPC_SHOP)
    {
        TITLEBOX("Close the other shop, trade or warehouse first");
        return;
    }
    Show(StallPage);
    salesTab = false;
    mine.ready = false;
    mine.asked = 0;
    mine.selected = 0;
}

void Hide()
{
    open = capture = dragging = false;
    menu = NoMenu;
    question = NoQuestion;
}

void LeaveWorld()
{
    Hide();
    QuestNavigator::ClearWaypoint();
    for (auto& list : lists) list = List();
    filter = Request();
    filter.currency = AnyCurrency;
    playerSearch[0] = 0;
    tab = 0;
    mine = other = Stall();
    sales.clear();
    salesReady = false;
    signs.clear();
    signsArriving.clear();
    drawnSigns.clear();
    ShopFigure::Clear();
    signsMap = homeMap = -1;
    homeAsked = 0;
    tips.clear();
    tipsAsked.clear();
    busy = 0;
    priceFor = 0;
    for (auto& town : towns)
    {
        if (town.texture) town.texture->Release();
        town.texture = nullptr;
        town.tried = false;
    }
}

void Render()
{
    static const bool prepared = (filter.currency = AnyCurrency, true);
    (void)prepared;
    UpdateSigns();
    // The button of the old personal shop opens the new one.
    if (WINDOW_ISOPEN_PERSONALSHOP_ME)
    {
        WINDOW_ISOPEN_PERSONALSHOP_ME = FALSE;
        if (page != StallPage || !open) ShowStall();
    }
    if (!open) return;
    if (!InTown() || (page == StallPage && (WINDOW_ISOPEN_WAREHOUSE || WINDOW_ISOPEN_TRADE || WINDOW_ISOPEN_NPC_SHOP))) { Hide(); return; }
    if (!Available() && !(INPUTBOX->IsOpen() && !MESSAGEBOX->IsOpen())) return;
    if (dragging && !MouseDown()) dragging = false;
    if (priceFor && page == StallPage && !busy && !INPUTBOX->IsOpen())
    {
        for (const auto& slot : mine.slots) if (slot.id == priceFor) { mine.selected = priceFor; AskPrice(slot, slot.currency); break; }
        priceFor = 0;
    }
    clicking = false;
    Panel();
}

void RenderFigures()
{
    if (signsMap == MAP_ID && InTown()) ShopFigure::Draw(signs, selectedShop);
}

void RenderFigureShadows()
{
    if (signsMap == MAP_ID && InTown()) ShopFigure::DrawShadows();
}

void RenderSigns(int x, int y, int z, int pitch, int yaw, int roll)
{
    drawnSigns.clear();
    selectedShop = 0;
    if (signs.empty() || signsMap != MAP_ID || !InTown()) return;
    RENDERER->SetCameraPosition(x, y, z, pitch, yaw, roll);
    struct Found { const ShopRow* shop; int depth; Point2D at; Rectangle2D body, box; std::string first, second; };
    std::vector<Found> found;
    for (const auto& shop : signs)
    {
        if (DistanceTo(signsMap, shop.x, shop.z) > 1100) continue;
        RECT rect{}, body{};
        Point2D at;
        int height = 0;
        if (!ShopFigure::Find(shop.shop, body, height)) body = RECT{};
        const int depth = RENDERER->GetRectangle2D(shop.x << 8, (shop.y + max(62, height + 8)) << 8, shop.z << 8, 256, 256, &rect, &at);
        if (depth <= 0 || at.iX < -200 || at.iX > RESOLUTION_WIDTH + 200 || at.iY < -100 || at.iY > RESOLUTION_HEIGHT + 100) continue;
        Found entry{&shop, depth, at};
        entry.first = Print("< %d Item%s >", int(shop.items), shop.items == 1 ? "" : "s");
        entry.second = Fit(CaptionFont(), Print("%s: %s", shop.seller, shop.title), 200);
        const int wide = max(Measure(CaptionFont(), entry.first), Measure(CaptionFont(), entry.second)) + 18;
        entry.box = {at.iX - wide / 2, at.iY - 40, wide, 38};
        // The figure is narrower than its rectangle.
        const int side = (body.right - body.left) / 5;
        entry.body = {body.left + side, body.top, body.right - body.left - 2 * side, body.bottom - body.top};
        found.push_back(entry);
    }
    // The nearest ones are drawn last and get the click.
    std::sort(found.begin(), found.end(), [](const Found& a, const Found& b) { return a.depth > b.depth; });
    // A character or NPC under the mouse goes before a figure.
    if (!open && Available())
        for (const auto& entry : found) if (Hover(entry.box) || (!UNITDATA_HOVER && Hover(entry.body))) selectedShop = entry.shop->shop;
    for (const auto& entry : found)
    {
        const auto& shop = *entry.shop;
        const auto& box = entry.box;
        const int wide = box.iWidth;
        const bool hover = selectedShop == shop.shop;
        DrawArt(PinArt, entry.at.iX - 15, box.iY - 36);
        Fill(box, hover ? gold : brass);
        Fill({box.iX + 1, box.iY + 1, box.iWidth - 2, box.iHeight - 2}, 0xE0120D0A);
        Caption({box.iX, box.iY + 2, wide, 17}, entry.first.c_str(), gold, DT_CENTER);
        Caption({box.iX, box.iY + 18, wide, 17}, entry.second.c_str(), shop.online ? pale : muted, DT_CENTER);
        for (int i = 0; i < 6; ++i) Fill({entry.at.iX - 5 + i, box.iY + box.iHeight + i, 11 - 2 * i, 1}, hover ? gold : brass);
        drawnSigns.push_back({{box.iX, box.iY - 34, box.iWidth, box.iHeight + 34}, entry.body, shop.shop, shop.x, shop.z});
    }
}

void Receive(const Reply& reply)
{
    const auto terminate = [](auto& text) { text[sizeof(text) - 1] = 0; };
    switch (reply.action)
    {
        case Browse:
        case Shops:
        {
            auto& list = lists[reply.action == Shops];
            if (reply.id != list.number) return;
            list.total = reply.total;
            list.askedFirst = -1;
            const auto store = [&](auto& rows, const auto* source)
            {
                rows.resize(list.total);
                for (int i = 0; i < reply.count && reply.first + i < list.total; ++i) rows[reply.first + i] = source[i];
            };
            if (reply.action == Shops)
            {
                store(list.shops, reply.Rows<ShopRow>());
                for (auto& row : list.shops) { terminate(row.title); terminate(row.seller); }
            }
            else
            {
                store(list.items, reply.Rows<Row>());
                for (auto& row : list.items) { terminate(row.name); terminate(row.seller); }
            }
            return;
        }
        case Signs:
            if (reply.id != MAP_ID) return;
            if (reply.first != int(signsArriving.size())) return;
            signsArriving.insert(signsArriving.end(), reply.Rows<ShopRow>(), reply.Rows<ShopRow>() + reply.count);
            if (reply.count && int(signsArriving.size()) < reply.total)
            {
                Request request;
                request.action = Signs;
                request.first = short(signsArriving.size());
                Send(request);
                return;
            }
            signs = signsArriving;
            for (auto& row : signs) { terminate(row.title); terminate(row.seller); }
            return;
        case Mine:
        case Visit:
        {
            auto& stall = reply.action == Mine ? mine : other;
            if (reply.action == Visit && (page != VisitPage || reply.id != other.card.shop)) return;
            const bool wasOpen = stall.card.secondsLeft > 0;
            stall.card = reply.Card();
            terminate(stall.card.title);
            terminate(stall.card.seller);
            stall.slots.assign(reply.Rows<SlotRow>(), reply.Rows<SlotRow>() + reply.count);
            for (auto& slot : stall.slots) terminate(slot.name);
            stall.received = TICKCOUNT;
            stall.ready = true;
            busy = 0;
            // The own sign appears at once.
            if (reply.action != Mine) return;
            if (wasOpen != (stall.card.secondsLeft > 0)) signsAsked = 0;
            if (!InTown()) return;
            if (!stall.card.secondsLeft)    // and the owner can walk at once
            {
                const auto* sign = OwnSign();
                if (sign) signs.erase(signs.begin() + (sign - signs.data()));
            }
            else if (homeMap != MAP_ID && stall.card.map != MAP_ID && Town(stall.card.map) &&
                std::any_of(stall.slots.begin(), stall.slots.end(), [](const SlotRow& slot) { return slot.price > 0 && !slot.display; }))
            {
                ShopFigure::Stand(stall.card.map, stall.card.x, 0, stall.card.z, 0);
                return;
            }
            homeMap = MAP_ID;
            return;
        }
        case Sales:
            sales.assign(reply.Rows<SaleRow>(), reply.Rows<SaleRow>() + reply.count);
            for (auto& sale : sales) { terminate(sale.name); terminate(sale.buyer); }
            salesReady = true;
            return;
        case Details:
        {
            if (tips.size() > 500) tips.clear();
            ::Item item;
            CopyMemory(&item, reply.body, sizeof(item));
            ItemData data;
            ZeroMemory(&data, sizeof(data));
            if (ITEMHANDLER->LoadItemImage(&item, &data)) CopyMemory(&tips[reply.id], &data, sizeof(data));
            return;
        }
        case Take:
        case Give:
        {
            ::Item item;
            CopyMemory(&item, reply.body, sizeof(item));
            if (reply.action == Take) RemoveFromBag(item, reply.id);
            else COINHANDLER->ReceiveItem(item);
            return;
        }
        case Notice:
        {
            auto card = *reply.Rows<NoticeCard>();
            terminate(card.text);
            busy = 0;
            Say(card.text, card.bad != 0);
            salesReady = false;
            return;
        }
    }
}

bool OnMouseClick(CMouse* mouse)
{
    const auto event = mouse->GetEvent();
    if (event == EMouseEvent::ClickUpL && capture) { capture = dragging = false; return true; }
    if (!open || !Available() || !Hover(Box())) return false;
    if (event != EMouseEvent::ClickDownL) return true;
    capture = true;
    auto* held = ITEMHANDLER->GetMouseItem();
    if (held->bValid)
    {
        // Dropped on the shop.
        if (page == StallPage && !salesTab && !question) Put(held, SlotUnder());
        return true;
    }
    clicking = true;
    Panel();
    clicking = false;
    return true;
}

bool OnSignClick(CMouse* mouse)
{
    if (mouse->GetEvent() != EMouseEvent::ClickDownL || !Available() || !InTown() || ITEMHANDLER->GetMouseItem()->bValid) return false;
    // The windows of the original game are at the bottom and do not take the click before this.
    const int y = MOUSEHANDLER->GetPosition()->iY;
    if (y > RESOLUTION_HEIGHT - 60 || ((WINDOW_ISOPEN_INVENTORY || WINDOW_ISOPEN_CHARACTERINFO || WINDOW_ISOPEN_SKILLS) && y > RESOLUTION_HEIGHT - 240) ||
        WINDOW_ISOPEN_WAREHOUSE || WINDOW_ISOPEN_TRADE || WINDOW_ISOPEN_NPC_SHOP) return false;
    if (!open) for (auto sign = drawnSigns.rbegin(); sign != drawnSigns.rend(); ++sign)
    {
        const bool close = DistanceTo(signsMap, sign->x, sign->z) <= Reach;
        // A click on a figure far away walks there.
        if (!Hover(sign->box) && (UNITDATA_HOVER || !close || !Hover(sign->body))) continue;
        if (!close) TITLEBOX("Move closer to the shop");
        else VisitShop(sign->shop);
        return capture = true;
    }
    if (!Holding()) return false;
    TITLEBOX("Close your shop before you walk away");
    return capture = true;
}

bool OnItemClick(ItemData* item)
{
    if (item && item->bValid && item->sItem.sItemID.ToItemID() == ITEMID_TeleportCore && Holding() && !(open && page == StallPage))
    {
        TITLEBOX("Close your shop before you leave");
        return true;
    }
    if (!open || page != StallPage || salesTab || question || !item || !item->bValid) return false;
    Put(item, -1);
    return true;
}

bool OnMouseScroll(CMouse* mouse)
{
    if (!open || !Available() || !Hover(Box())) return false;
    const int steps = mouse->GetDistance();
    if (page == MarketPage && !menu) lists[tab].scroll = max(0, min(lists[tab].scroll - steps * 3, max(0, lists[tab].total - RowsShown)));
    else if (page == StallPage && salesTab) salesScroll -= steps * 3;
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
    if (question) question = NoQuestion;
    else if (menu) menu = NoMenu;
    else if (page == MapPage) page = MarketPage;
    else Hide();
    return true;
}
}
