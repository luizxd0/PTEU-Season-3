#pragma once

class ItemData;

// Crystals of one kind share a place in the bag and show their number. Each of them stays an item of its own
// with its own ids, because that is how the server and the saves know them. Only the position is shared.
namespace CrystalStack
{
    enum Layer { Shade, Picture, Layers };

    ItemData* Find(ItemData* page, ItemData& item);     // A crystal whose stack has room for this one
    bool Covered(ItemData* page, int index);            // Below another crystal of its stack
    bool HasRoom(ItemData* item);                       // On the selected page
    bool Place(ItemData* item);

    // The crystal on the cursor. Without Shift the rest of its stack follows it.
    void PickedUp();
    void Aim(ItemData* item);                           // After the game looked at the place under it
    void Dropped(ItemData* item);

    void BeginDraw();
    int Draw(Layer layer, int x, int y);                // Number of items there, or 0 when that was drawn already
}
