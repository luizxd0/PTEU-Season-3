#pragma once
#include "../../shared/Dex.h"

class CMouse;
class CKeyboard;

namespace Dex
{
    bool IsOpen();
    void Toggle();
    void Close();
    void LeaveWorld();
    void Render();
    void Receive(const Reply& reply);
    bool DrawItem(Rectangle2D box, unsigned code);   // The picture of an item, also while the Dex is closed
    bool OnMouseClick(CMouse* mouse);
    bool OnMouseScroll(CMouse* mouse);
    void OnMouseMove(CMouse* mouse);
    bool OnKeyPress(CKeyboard* keyboard);
}
