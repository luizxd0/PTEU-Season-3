#pragma once
#include "../../shared/Market.h"

class CMouse;
class CKeyboard;
class ItemData;

// The Market window, the own shop, the shops of others and their signs in the town. See shared/Market.h.
namespace Market
{
    bool IsOpen();
    bool InTown();
    void Toggle();              // The Market window
    void ShowStall();           // The own shop
    void Hide();
    void LeaveWorld();
    void Render();
    bool Holding();             // The own shop is open here, and the character stays with it
    void Hold();                // Before the world step
    void RenderFigures();       // The characters at the shops, together with the other characters
    void RenderFigureShadows();
    void RenderSigns(int x, int y, int z, int pitch, int yaw, int roll);
    void Receive(const Reply& reply);
    bool OnMouseClick(CMouse* mouse);
    bool OnSignClick(CMouse* mouse);        // Behind every window
    bool OnItemClick(ItemData* item);       // Right click in the bag
    bool OnMouseScroll(CMouse* mouse);
    void OnMouseMove(CMouse* mouse);
    bool OnKeyPress(CKeyboard* keyboard);
}
