#include "stdafx.h"
#include "ShopFigure.h"
#include <algorithm>

namespace ShopFigure
{
namespace
{
using namespace Market;

constexpr int Most = 32, Sight = 1500;  // figures at once, and how far away they are drawn
constexpr int LoadPause = 60;           // ms between two models, so a full town does not stop the game
const char* const Folder = "char\\tmABCD\\";

struct Figure
{
    ShopRow shop{};
    UnitData* unit = nullptr;           // null if the models could not be loaded
    bool wanted = false, drawn = false;
};
std::vector<Figure> figures;
std::vector<UnitData*> spare;
DWORD loaded = 0, moved = 0;

__int64 Square(const ShopRow& shop, const Point3D& to)
{
    const __int64 x = shop.x - (to.iX >> 8), z = shop.z - (to.iZ >> 8);
    return x * x + z * z;
}

void Release(Figure& figure)
{
    if (!figure.unit) return;
    figure.unit->Free();
    spare.push_back(figure.unit);
    figure.unit = nullptr;
}

UnitData* Load(const ShopRow& shop)
{
    UnitData* unit;
    if (spare.empty()) unit = new UnitData;
    else { unit = spare.back(); spare.pop_back(); }
    ZeroMemory(unit, sizeof(UnitData));
    unit->Init();
    unit->iPoisonOverlay = 0;           // starts at 256, which is all green
    auto& data = unit->sCharacterData;
    data.iType = CHARACTERTYPE_Player;
    data.iClass = ECharacterClass(shop.look.job);
    STRINGCOPY(data.szName, shop.seller);
    unit->iLoadedMapIndex = UNITDATA->iLoadedMapIndex;

    char body[64], head[64] = {};
    sprintf_s(body, "%s%s", Folder, shop.look.body);
    if (shop.look.head[0]) sprintf_s(head, "%s%s", Folder, shop.look.head);
    SETPLAYERPATTERN(unit, body, head);
    // Without its model the unit stays invisible.
    if (!unit->bVisible || !unit->pcBodyMeshContainer || !unit->pcBoneContainer || !unit->psModelAnimation)
    {
        unit->Free();
        spare.push_back(unit);
        return nullptr;
    }
    if (shop.look.left) ITEMHANDLER->EquipItem(unit, EItemID(shop.look.left), 2);
    if (shop.look.right) ITEMHANDLER->EquipItem(unit, EItemID(shop.look.right), 1);
    for (auto* tool : {&unit->sLeftHandTool, &unit->sRightHandTool})
    {
        tool->iBlinkSpeed = 0;
        tool->bStarEffect = FALSE;
    }
    unit->Animate(ANIMATIONTYPE_Idle);

    unit->sPosition.iX = shop.x << 8;
    unit->sPosition.iY = unit->iFloorHeight = shop.y << 8;
    unit->sPosition.iZ = shop.z << 8;
    unit->sAngle.iY = shop.look.angle;
    unit->bActive = TRUE;
    return unit;
}

// The nearest shops get a figure. One model is loaded at a time.
void Update(const std::vector<ShopRow>& shops)
{
    std::vector<std::pair<__int64, const ShopRow*>> near_;
    for (const auto& shop : shops)
    {
        const __int64 far_ = Square(shop, UNITDATA->sPosition);
        if (shop.look.Valid() && far_ < __int64(Sight) * Sight) near_.push_back({far_, &shop});
    }
    std::sort(near_.begin(), near_.end());
    if (near_.size() > Most) near_.resize(Most);

    for (auto& figure : figures) figure.wanted = false;
    const ShopRow* next = nullptr;
    for (const auto& entry : near_)
    {
        const auto& shop = *entry.second;
        const auto found = std::find_if(figures.begin(), figures.end(), [&](const Figure& figure)
        {
            return figure.shop.shop == shop.shop && figure.shop.x == shop.x && figure.shop.y == shop.y && figure.shop.z == shop.z &&
                !memcmp(&figure.shop.look, &shop.look, sizeof(shop.look));
        });
        if (found != figures.end()) found->wanted = true;
        else if (!next) next = &shop;
    }
    for (auto& figure : figures) if (!figure.wanted) Release(figure);
    figures.erase(std::remove_if(figures.begin(), figures.end(), [](const Figure& figure) { return !figure.wanted; }), figures.end());
    if (next && TICKCOUNT - loaded >= LoadPause)
    {
        Figure figure;
        figure.shop = *next;
        figure.unit = Load(*next);
        figures.push_back(figure);
        loaded = TICKCOUNT;
    }
}

// An owner in the game stands at the shop in person.
bool OwnerIsHere(const ShopRow& shop)
{
    const auto here = [&](UnitData* unit)
    {
        return Square(shop, unit->sPosition) < 16 * 16 && !_stricmp(unit->sCharacterData.szName, shop.seller);
    };
    if (here(UNITDATA)) return true;
    for (int i = 0; i < MAX_UNITS; ++i)
    {
        auto unit = UNITGAME->pcaUnitData + i;
        if (unit->bActive && unit->bVisible && unit->IsPlayer() && here(unit)) return true;
    }
    return false;
}
}

Look Own()
{
    Look look{};
    const auto name = [](char (&to)[24], const char* path)
    {
        for (const char* at = path; *at; ++at) if (*at == '\\' || *at == '/') path = at + 1;
        if (strlen(path) < sizeof(to)) strcpy_s(to, path);
    };
    auto& data = UNITDATA->sCharacterData;
    name(look.body, data.Player.szBodyModel);
    name(look.head, data.Player.szHeadModel);
    look.left = unsigned(UNITDATA->sLeftHandTool.eItemID);
    look.right = unsigned(UNITDATA->sRightHandTool.eItemID);
    if (!Look::Hand(look.left)) look.left = 0;
    if (!Look::Hand(look.right)) look.right = 0;
    look.angle = short(UNITDATA->sAngle.iY & PTANGLE_Mask);
    look.job = char(data.iClass);
    return look;
}

void Draw(const std::vector<ShopRow>& shops, int selected)
{
    for (auto& figure : figures) figure.drawn = false;
    if (UNITDATA->iLoadedMapIndex < 0) return;
    Update(shops);
    const int passed = int(min(DWORD(200), DWORD(TICKCOUNT - moved)));
    moved = TICKCOUNT;
    const int r = RENDERER->r, g = RENDERER->g, b = RENDERER->b, a = RENDERER->a;
    for (auto& figure : figures)
    {
        auto unit = figure.unit;
        if (!unit || !unit->bActive || !unit->pcBody || unit->pcBody->iCount <= 0 || OwnerIsHere(figure.shop)) continue;
        unit->iFrame += passed * 28 / 5;    // 80 for each of the 70 steps per second of the game
        if (unit->iFrame >= unit->iEndFrame) unit->iFrame = unit->iStartFrame;
        unit->iLoadedMapIndex = UNITDATA->iLoadedMapIndex;
        unit->dwLastActiveTime = TICKCOUNT;
        if (figure.shop.shop == selected)
        {
            for (BOOL small_ : {TRUE, FALSE})
                if (DX::cSelectGlow1.Begin(D3DCOLOR_ARGB(255, 255, 255, 255), small_))
                {
                    RenderUnitData(unit);
                    DX::cSelectGlow1.End(small_);
                }
            RENDERER->r = r + 40;
            RENDERER->g = g + 60;
            RENDERER->b = b + 60;
        }
        RenderUnitData(unit);
        figure.drawn = unit->bRendered != FALSE;
        RENDERER->r = r;
        RENDERER->g = g;
        RENDERER->b = b;
        RENDERER->a = a;
    }
}

void DrawShadows()
{
    for (auto& figure : figures) if (figure.drawn && figure.unit) CALLT(0x00420C00, (DWORD)figure.unit);
}

bool Find(int shop, RECT& body, int& height)
{
    for (const auto& figure : figures)
    {
        if (figure.shop.shop != shop || !figure.drawn || !figure.unit) continue;
        body = figure.unit->rRenderRectangle;
        height = figure.unit->iModelHeight >> 8;
        return true;
    }
    return false;
}

void Clear()
{
    for (auto& figure : figures) Release(figure);
    figures.clear();
}

void Stand(int map, int x, int y, int z, int angle)
{
    if (map != MAP_ID)
    {
        using WarpField = BOOL(__cdecl*)(int map, int* x, int* z);
        int startX = 0, startZ = 0;
        if (!reinterpret_cast<WarpField>(0x00443E20)(map, &startX, &startZ)) return;
    }
    UNITDATA->bWalking = FALSE;
    UNITDATA->SetPosition(x << 8, y ? (y << 8) + 512 : 0, z << 8, 0, angle, 0);   // It takes 512 off the height
    *CAMERAPOSITION = UNITDATA->sPosition;
    *CAMERATARGETPOSITION = UNITDATA->sPosition;
}
}
