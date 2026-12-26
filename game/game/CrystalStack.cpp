#include "stdafx.h"
#include "CrystalStack.h"
#include <vector>

namespace CrystalStack
{
namespace
{
// A page has 100 records for its items. 14 of them can be worn, two belong to the weapon switch and 72 are
// needed when every cell holds an item. A crystal takes four cells, so a stack of four never needs more than
// these. Only the crystals above that use up the rest. An item without a record would be lost.
const int MaxStack = 10, OwnCells = 4, MaxExtra = 10;

struct Held
{
    int check[2] = {}, neighbor[2] = {};                // The crystal on the cursor and one that stayed
    Point2D from{};
} held;

struct Plan
{
    bool moves = false;
    int code = 0;
    Point2D from{}, to{};
} plan;

struct Shown
{
    int x, y, count;
    bool drawn[Layers];
};
std::vector<Shown> shown;

int Code(ItemData& item)
{
    const int code = item.sBaseItemID.ToInt();
    return code ? code : item.sItem.sItemID.ToInt();
}

bool IsCrystal(int code) { return (unsigned(code) & 0xFFFF0000) == ITEMTYPE_MonsterCrystal; }

bool Same(const Point2D& a, const Point2D& b) { return a.iX == b.iX && a.iY == b.iY; }

bool At(ItemData& item, int code, const Point2D& place)
{
    return item.bValid && !item.iItemSlot && Same(item.sPosition, place) && Code(item) == code;
}

int Count(ItemData* page, int code, const Point2D& place)
{
    int count = 0;
    for (int i = 0; i < INVENTORY_DATACOUNT; ++i) count += At(page[i], code, place);
    return count;
}

int Extra(int count) { return max(0, count - OwnCells); }

int Extra(ItemData* page)
{
    int extra = 0;
    for (int i = 0; i < INVENTORY_DATACOUNT; ++i)
        if (page[i].bValid && !page[i].iItemSlot && IsCrystal(Code(page[i])) && !Covered(page, i))
            extra += Extra(Count(page, Code(page[i]), page[i].sPosition));
    return extra;
}

// Room for one more, and for others that come from a stack on the same page.
bool Room(ItemData* page, int code, const Point2D& place, int others = 0)
{
    const int count = Count(page, code, place), sum = count + others + 1;
    return sum <= MaxStack && Extra(page) - Extra(count) - Extra(others) + Extra(sum) <= MaxExtra;
}

int Overlap(ItemData& item, ItemData& other)
{
    const Point2D& a = item.sPlacePosition;
    const Point2D& b = other.sPosition;
    const int width = min(a.iX + item.iWidth, b.iX + other.iWidth) - max(a.iX, b.iX);
    const int height = min(a.iY + item.iHeight, b.iY + other.iHeight) - max(a.iY, b.iY);
    return width > 0 && height > 0 ? width * height : 0;
}

// The rest of the stack is still where the crystal on the cursor came from.
bool Follows(ItemData& item)
{
    if (!held.check[0] || item.sItem.iChk1 != held.check[0] || item.sItem.iChk2 != held.check[1] ||
        (GetAsyncKeyState(VK_SHIFT) & 0x8000) || !Room(INVENTORYITEMS, Code(item), held.from))
        return false;
    for (int i = 0; i < INVENTORY_DATACOUNT; ++i)
        if (At(INVENTORYITEMS[i], Code(item), held.from) && INVENTORYITEMS[i].sItem.iChk1 == held.neighbor[0] &&
            INVENTORYITEMS[i].sItem.iChk2 == held.neighbor[1])
            return true;
    return false;
}
}

bool Covered(ItemData* page, int index)
{
    ItemData& item = page[index];
    if (!item.bValid || item.iItemSlot || !IsCrystal(Code(item))) return false;
    for (int i = 0; i < index; ++i)
        if (At(page[i], Code(item), item.sPosition)) return true;
    return false;
}

ItemData* Find(ItemData* page, ItemData& item)
{
    const int code = Code(item);
    if (!IsCrystal(code)) return nullptr;
    for (int i = 0; i < INVENTORY_DATACOUNT; ++i)
        if (page[i].bValid && !page[i].iItemSlot && Code(page[i]) == code && !Covered(page, i) &&
            Room(page, code, page[i].sPosition))
            return &page[i];
    return nullptr;
}

bool HasRoom(ItemData* item) { return item && Find(INVENTORYITEMS, *item); }

bool Place(ItemData* item)
{
    if (!item || !item->bValid) return false;
    const ItemData* stack = Find(INVENTORYITEMS, *item);
    if (!stack) return false;
    const int slot = item->iItemSlot;
    const Point2D place = item->sPlacePosition;
    item->iItemSlot = 0;
    item->sPlacePosition = stack->sPosition;
    if (CALLT_WITH_ARG2(0x004BB3F0, 0x035EBB20, (DWORD)item, TRUE)) return true;    // SetInvenItem
    item->iItemSlot = slot;
    item->sPlacePosition = place;
    return false;
}

void PickedUp()
{
    held = Held();
    ItemData* item = ITEMHANDLER->GetMouseItem();
    if (!item || !item->bValid || !IsCrystal(Code(*item))) return;
    for (int i = 0; i < INVENTORY_DATACOUNT; ++i)
    {
        ItemData& other = INVENTORYITEMS[i];
        // The game may clear the record of the crystal itself only after this.
        if (!At(other, Code(*item), item->sOldPosition) ||
            (other.sItem.iChk1 == item->sItem.iChk1 && other.sItem.iChk2 == item->sItem.iChk2)) continue;
        held.check[0] = item->sItem.iChk1;
        held.check[1] = item->sItem.iChk2;
        held.neighbor[0] = other.sItem.iChk1;
        held.neighbor[1] = other.sItem.iChk2;
        held.from = item->sOldPosition;
        return;
    }
}

void Aim(ItemData* item)
{
    int& state = *reinterpret_cast<int*>(0x035EB5F4);       // 1 free, 2 swaps with one item, 3 blocked
    int* const box = reinterpret_cast<int*>(0x035EB640);    // The highlighted cells: x, y, width, height
    int* const under = reinterpret_cast<int*>(0x035EB650);  // The items below it, counted from 1

    plan = Plan();
    if (!item || !item->bValid || item->iItemSlot || state < 1 || state > 3 || !IsCrystal(Code(*item))) return;

    const int code = Code(*item);
    const bool follows = Follows(*item);
    ItemData* stack = nullptr;
    int most = 0, blocking = 0;
    for (int i = 0; i < INVENTORY_DATACOUNT; ++i)
    {
        ItemData& other = INVENTORYITEMS[i];
        if (!other.bValid || other.iItemSlot || (follows && At(other, code, held.from))) continue;
        const int overlap = Overlap(*item, other);
        if (!overlap) continue;
        ++blocking;
        if (overlap <= most || Code(other) != code || !Room(INVENTORYITEMS, code, other.sPosition)) continue;
        stack = &other;
        most = overlap;
    }
    if (stack)
    {
        item->sPlacePosition = stack->sPosition;
        plan.moves = follows && Room(INVENTORYITEMS, code, stack->sPosition, Count(INVENTORYITEMS, code, held.from));
    }
    else if (follows && !blocking) plan.moves = true;
    else return;                                            // Like any other item

    plan.code = code;
    plan.from = held.from;
    plan.to = item->sPlacePosition;
    state = 1;
    under[0] = under[1] = 0;
    box[0] = plan.to.iX;
    box[1] = plan.to.iY;
}

void Dropped(ItemData* item)
{
    if (plan.moves && item && Same(item->sPlacePosition, plan.to) && !Same(plan.from, plan.to))
    {
        for (int i = 0; i < INVENTORY_DATACOUNT; ++i)
            if (At(INVENTORYITEMS[i], plan.code, plan.from))
                INVENTORYITEMS[i].sPosition = INVENTORYITEMS[i].sPlacePosition = plan.to;
        ITEMHANDLER->ValidateInventoryItems();              // The checksum includes the positions
    }
    plan = Plan();
    held = Held();
}

void BeginDraw()
{
    shown.clear();
    for (int i = 0; i < INVENTORY_DATACOUNT; ++i)
    {
        ItemData& item = INVENTORYITEMS[i];
        if (!item.bValid || item.iItemSlot || !IsCrystal(Code(item)) || Covered(INVENTORYITEMS, i)) continue;
        const int count = Count(INVENTORYITEMS, Code(item), item.sPosition);
        if (count > 1) shown.push_back({ item.sPosition.iX, item.sPosition.iY, count, {} });
    }
}

int Draw(Layer layer, int x, int y)
{
    for (auto& stack : shown)
        if (stack.x == x && stack.y == y)
        {
            if (stack.drawn[layer]) return 0;
            stack.drawn[layer] = true;
            return stack.count;
        }
    return 1;
}
}
