#pragma once

class ItemData;
class Point3D;
class CMouse;
class CKeyboard;
struct Skill;
struct Item;

struct AutoPlayTimePacket;
namespace PartyFinder { struct Result; }

namespace AutoPlay
{
    bool Running();
    bool Hunting(); // Running and not paused by a manual walk

    // For auto pathing, which moves the character while Auto Play has nothing to do.
    bool Busy();
    bool ManualWalk();
    bool Unavailable(); // This map does not allow it, such as a town
    void Begin();
    void Finish(const char* reason);
    bool NextQuest();   // Settings for when the tracked quest is done
    bool HandIn();
    void ReceiveFinder(const PartyFinder::Result& result);
    void ReceiveTime(const AutoPlayTimePacket& reply);
    bool AutoAcceptParty();
    void ObservePickup(Item& item);
    bool CanFitOtherPage(ItemData* item);
    bool PlaceOnOtherPage(ItemData* item);

    // The inventory page that is not selected, for items from outside the hunt.
    bool BagBusy();
    bool FitsOtherPage(ItemData* item);
    bool StoreOnOtherPage(ItemData* item);
    bool DrinkPotion(ItemData* potion); // From either page

    // Only native ground pickup dispatch can route items to the other bag.
    class PickupScope
    {
        bool previous;
        int inventoryOpen;
    public:
        explicit PickupScope(bool pickup);
        ~PickupScope();
    };
    void Update();
    void LeaveWorld();
    void Render();
    void ClosePanels();
    void OpenFinder();
    void RenderWorldRanges(int x, int y, int z, int pitch, int yaw, int roll);
    void RenderMapRanges(const Point3D& center, int x, int y, int scale);
    bool OnMouseClick(CMouse* mouse);
    bool OnMouseScroll(CMouse* mouse);
    void BeginManualWalk();
    void EndManualWalk();
    void OnMouseMove(CMouse* mouse);
    bool OnKeyPress(CKeyboard* keyboard);

    // The legacy engine reads the bound skill during its simulation step.
    // Restore the player's binding before returning to input and rendering.
    class FrameSkill
    {
        Skill* original = nullptr;
        Skill* selected = nullptr;
    public:
        FrameSkill();
        ~FrameSkill();
    };
}
